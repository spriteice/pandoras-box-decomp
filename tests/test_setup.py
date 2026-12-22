"""Offline tests for both sides of PC setup. No WSL, apt or network access."""
from contextlib import redirect_stdout
import hashlib
import io
import os
from pathlib import Path, PureWindowsPath
import re
import stat
import subprocess
import sys
import tarfile
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import call, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import pins
import setup_distro as linux
import setup_pc as pc
import setup_toolchain as tools


def result(stdout="", code=0, stderr=""):
    return subprocess.CompletedProcess([], code, stdout, stderr)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def archive(*files):
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz") as tar:
        for name, data in files:
            info = tarfile.TarInfo(name)
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
    return buf.getvalue()


class Config(unittest.TestCase):
    def test_downloads(self):
        cfg = tools.load()
        distro, codex, diff = cfg["distro"], cfg["codex"], cfg["objdiff"]
        for url in (distro["image_url"], codex["base_url"], diff["url"]):
            self.assertTrue(url.startswith("https://"))
        cli, host = codex["archive"]
        self.assertNotIn("sha256_installed", cli)
        for digest in (distro["image_sha256"], cli["sha256"], host["sha256"],
                       host["sha256_installed"], diff["sha256"]):
            self.assertRegex(digest, r"^[a-f0-9]{64}$")
        self.assertIn(codex["version"], codex["base_url"])
        self.assertIn(diff["version"], diff["url"])
        self.assertIn(diff["version"], diff["path"])
        self.assertEqual(Path(codex["dir"]) / "current" / cli["install_as"],
                         Path(linux.gpt_task.DEFAULT_CODEX))
        self.assertEqual(host["install_as"], linux.gpt_task.CODE_MODE_HOST)

    def test_packages(self):
        cfg = tools.load()
        packages = {}
        for p in cfg["apt"]:
            self.assertTrue(p["package"])
            self.assertNotIn(p["package"], packages)
            self.assertIsInstance(p.get("recommends", False), bool)
            packages[p["package"]] = p
        self.assertTrue(packages["wine"]["recommends"])
        for name in ("python3", "python3-venv"):
            self.assertEqual(packages[name]["version_prefix"], cfg["venv"]["python"])
        self.assertFalse(set("bubblewrap g++ cmake clang libclang-dev lld llvm patch git "
                             "linux-libc-dev-i386-cross libc6-dev-i386 ca-certificates".split())
                         - packages.keys())

    def test_wine_and_wibo(self):
        self.assertEqual(str(linux.wine_prefix()), "/opt/wineprefix")
        build = (ROOT / "tools/wibo/build.sh").read_text()
        version = re.search(r"^VERSION=(.+)$", build, re.M)[1]
        default = re.search(r"^PREFIX=\${GOW_WIBO_PREFIX:-(.*)}$", build, re.M)[1]
        self.assertEqual(default.replace("$VERSION", version), tools.load()["wibo"]["patched_dir"])
        self.assertIn('install -m 644 "$PATCH" "$PREFIX/no-dump.patch"', build)


class Setup(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.output = self.enterContext(redirect_stdout(io.StringIO()))
        self.download = self.enterContext(patch("urllib.request.urlopen",
                                                side_effect=AssertionError("unexpected download")))
        self.report = pins.Report(False)
        self.check = pins.Report(True)
        self.cfg = tools.load()


class Windows(Setup):
    forbidden = {"--shutdown", "--unregister", "--terminate", "--set-default",
                 "--set-default-version", "--update"}

    def setUp(self):
        super().setUp()
        self.distro = dict(self.cfg["distro"], image_sha256=sha(b"image"))
        self.args = SimpleNamespace(distro="test", location=self.root / "new", image=None)
        self.commands = []
        self.names = "other\r\n"
        self.version = self.distro["version_id"]
        self.probe_code = 0
        self.distro_code = 0
        self.enterContext(patch("subprocess.run", side_effect=self.fake_wsl))

    def fake_wsl(self, command, *, env, capture_output):
        self.assertEqual(env["WSL_UTF8"], "1")
        # Only the long distro run streams its output instead of capturing it.
        self.assertEqual(capture_output, "tools/setup_distro.py" not in command)
        self.assertFalse(self.forbidden.intersection(command))
        self.commands.append(command)
        if command == ["wsl", "--list", "--quiet"]:
            return result(self.names.encode("utf-16"), stderr=b"")
        if command[:2] == ["wsl", "--import"]:
            self.assertEqual(Path(command[4]).read_bytes(), b"image")
            return result(b"", stderr=b"")
        prefix = ["wsl", "-d", "test", "-u", "root", "--cd", str(ROOT), "--",
                  "env", "GOW_CPUS=0-3", "GOW_JOBS=4", "sh", "tools/limit.sh"]
        self.assertEqual(command[:len(prefix)], prefix)
        if command[-1] == "/etc/os-release":
            return result(f'VERSION_ID="{self.version}"\n'.encode(), stderr=b"")
        if command[-1] == "command -v python3":
            return result(b"", self.probe_code, b"")
        if "tools/setup_distro.py" in command:
            return result(None, self.distro_code, None)
        return result(b"", stderr=b"")

    def ensure(self, report=None):
        return pc.ensure_distro(report or self.report, self.args, self.distro)

    def test_decode(self):
        name = "test\r\n"
        for encoding in ("utf-8", "utf-16", "utf-16-le"):
            self.assertEqual(pc.decode(name.encode(encoding)), name)
        self.assertEqual(pc.decode(b"t\0e\0s\0t\0\0\0"), "test")
        self.assertEqual(pc.decode("café".encode()), "café")

    def test_paths(self):
        root = PureWindowsPath("X:" + "/project folder")
        for child in ("repo", "worktrees/topic"):
            self.assertEqual(pc.project_dir(root / child), root)
        self.assertEqual(pc.translate(root), "/mnt/x/project folder")
        with self.assertRaises(ValueError):
            pc.translate("relative")

    def test_missing_and_unsafe_locations(self):
        self.assertFalse(self.ensure(self.check))
        self.assertEqual(self.check.problems, 1)
        self.args.location = None
        with self.assertRaisesRegex(ValueError, "--location"):
            self.ensure()
        self.args.location = self.root
        (self.root / "keep").touch()
        with self.assertRaisesRegex(ValueError, "empty"):
            self.ensure()
        self.assertEqual(self.commands, [["wsl", "--list", "--quiet"]] * 3)

    def test_image_checked_before_import_and_kept(self):
        image = self.args.image = self.root / "image.wsl"
        image.write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.ensure()
        self.assertEqual(len(self.commands), 1)
        self.assertEqual(image.read_bytes(), b"bad")
        image.write_bytes(b"image")
        self.args.location.mkdir()
        self.assertTrue(self.ensure())
        self.assertEqual(self.commands[-1], ["wsl", "--import", "test", str(self.args.location),
                                             str(image), "--version", "2"])
        self.assertTrue(image.exists())

    def test_clean_download_on_success_and_mismatch(self):
        self.download.side_effect = [io.BytesIO(b"bad"), io.BytesIO(b"image")]
        with patch.object(tempfile, "gettempdir", return_value=str(self.root)):
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                self.ensure()
            self.assertEqual(len(self.commands), 1)
            self.assertTrue(self.ensure())
        self.assertEqual(list(self.root.glob("gow-setup*")), [])
        self.download.assert_called_with(self.distro["image_url"])

    def test_present_check_and_no_bootstrap(self):
        self.names += "TEST\r\n"
        self.assertTrue(self.ensure(self.check))
        project = "/mnt/x/project folder"
        pc.setup_linux(self.check, self.args, self.distro, project)
        self.assertEqual(self.check.problems, 0)
        self.assertEqual(len(self.commands), 4)
        self.assertEqual(self.commands[-1][-7:], ["python3", "-I", "-u", "tools/setup_distro.py",
                                                  "--check", "--project-dir", project])

    def test_failed_distro_run_is_a_problem(self):
        self.distro_code = 1
        pc.setup_linux(self.report, self.args, self.distro, "/project")
        self.assertEqual(self.report.problems, 1)
        self.assertIn("setup_distro.py exited 1", self.output.getvalue())

    def test_bootstrap_only_on_right_release_in_install_mode(self):
        self.version = "other"
        with self.assertRaisesRegex(ValueError, "VERSION_ID"):
            pc.setup_linux(self.report, self.args, self.distro, "/project")
        self.assertEqual(len(self.commands), 1)
        self.version = self.distro["version_id"]
        self.probe_code = 1
        with self.assertRaisesRegex(ValueError, "missing python3"):
            pc.setup_linux(self.check, self.args, self.distro, "/project")
        self.assertEqual(len(self.commands), 3)
        pc.setup_linux(self.report, self.args, self.distro, "/project")
        self.assertEqual(self.commands[-3][-2:], ["apt-get", "update"])
        self.assertEqual(self.commands[-2][-5:], ["apt-get", "install", "-y",
                                                   "--no-install-recommends", "python3"])
        self.assertNotIn("--check", self.commands[-1])

    def test_dash_reports_missing_python_with_exit_127(self):
        self.probe_code = 127
        pc.setup_linux(self.report, self.args, self.distro, "/project")
        self.assertIn("install", self.commands[-2])
        self.probe_code = 2
        with self.assertRaisesRegex(ValueError, "probe failed"):
            pc.setup_linux(self.report, self.args, self.distro, "/project")
        self.assertEqual(self.commands[-1][-1], "command -v python3")

    def test_option_cannot_be_distro_name(self):
        for option in self.forbidden:
            with self.assertRaises(ValueError):
                pc.wsl_command(option, command=["true"])
            with self.assertRaises(ValueError):
                pc.wsl_command(option, location="dir", image="image")

    def test_platform_and_main(self):
        with patch.object(pc, "os", name="posix") as platform:
            platform.name = "posix"
            self.assertEqual(pc.main([]), 1)
        self.assertFalse(self.commands)
        self.names = "test"
        with patch.object(pc, "os", wraps=os) as platform, patch.object(pc, "translate",
                return_value="/project"), patch.object(pins, "venv") as venv, \
                patch.object(pc, "guard") as guard:
            platform.name = "nt"
            self.assertEqual(pc.main(["--distro", "test", "--check"]), 0)
            self.assertTrue(venv.call_args.kwargs["windows"])
            guard.assert_called_once()
        self.assertIn("setup_pc: 0 problems", self.output.getvalue())
        self.assertIn("auto-mode", self.output.getvalue())

    def test_guard(self):
        git = self.root / "Git/cmd/git.exe"
        git.parent.mkdir(parents=True)
        git.touch()
        with patch.dict(os.environ, ProgramFiles=str(self.root)), patch.object(pins, "run") as run:
            run.return_value = result(code=1)
            pc.guard(self.check)
            self.assertEqual(self.check.problems, 1)
            self.assertEqual(run.call_count, 1)
            pc.guard(self.report)
            self.assertEqual(run.call_args.args[0], [str(git), "-C", str(ROOT), "config",
                                                     "core.hooksPath", ".githooks"])
            git.unlink()
            run.return_value = result(".githooks\n")
            pc.guard(self.report)
            self.assertEqual(run.call_count, 4)
            self.assertEqual(run.call_args.args[0][0], "git")


class Venv(Setup):
    def setUp(self):
        super().setUp()
        self.enterContext(patch.object(pins, "ROOT", self.root))
        self.cfg = dict(self.cfg["venv"], path=str(self.root / "venv"), requirements="packages")
        self.req = self.root / "packages"
        self.req.write_text("# comment\nPyYAML==1 \\\n   --hash=sha256:abc\nA_B==2 # via\n")
        self.frozen = "pyyaml==1\na-b==2\n"

    def test_freeze(self):
        wanted = pins.packages(self.req.read_text())
        self.assertEqual(wanted, {"pyyaml": "1", "a-b": "2"})
        self.assertEqual(pins.differences(wanted, pins.packages(self.frozen, freeze=True)), [])
        self.assertEqual(pins.differences(wanted, pins.packages("a.b==3\nextra==1", freeze=True)),
                         ["pyyaml==1 missing", "a-b==3, expected 2", "extra package extra"])
        self.assertIn("splat64", pins.packages((ROOT / "config/requirements.txt").read_text()))

    def test_both_create_install_and_recheck(self):
        for windows, launcher, directory, exe in (
                (True, ["py", "-3.12"], ".venv", "Scripts/python.exe"),
                (False, ["python3"], "venv", "bin/python")):
            python = str(self.root / directory / exe)
            pip = [python, "-m", "pip"]
            with patch.object(pins, "run", side_effect=[result(), result("Python 3.12.3"),
                       result(), result(), result(self.frozen)]) as run:
                pins.venv(self.report, self.cfg, windows=windows)
                self.assertEqual(run.call_args_list, [
                    call([*launcher, "-m", "venv", str(self.root / directory)]),
                    call([python, "--version"]),
                    call([*pip, "freeze"], env=dict(os.environ, PYTHONDONTWRITEBYTECODE="1")),
                    call([*pip, "install", "--require-hashes", "-r", str(self.req)]),
                    call([*pip, "freeze"])])
        self.assertEqual(self.report.problems, 0)

    def test_check_reports_python_and_package_differences_together(self):
        path = Path(self.cfg["path"])
        path.mkdir()
        (path / "pyvenv.cfg").touch()
        with patch.object(pins, "run", side_effect=[result("Python 3.11.1"), result("other==1")]):
            pins.venv(self.check, self.cfg)
            self.assertEqual(self.check.problems, 4)

    def test_check_wrong_python_and_matching_rerun_never_install(self):
        path = Path(self.cfg["path"])
        with patch.object(pins, "run", side_effect=[
                result("Python 3.11.1"), result("Python 3.12.1"), result(self.frozen),
                result("Python 3.12.1"), result("other==1")]) as run:
            pins.venv(self.check, self.cfg)
            run.assert_not_called()
            path.mkdir()
            (path / "pyvenv.cfg").touch()
            pins.venv(self.report, self.cfg)
            self.assertTrue(path.is_dir())
            self.assertEqual(run.call_count, 1)
            pins.venv(self.report, self.cfg)
            pins.venv(self.check, self.cfg)
            self.assertEqual(self.report.problems, 1)
            self.assertEqual(self.check.problems, 4)


class Packages(Setup):
    packages = [dict(package="a", version_prefix="2"), dict(package="b"),
                dict(package="c", recommends=True)]

    def test_dpkg_query_and_plan(self):
        cfg = dict(apt=self.packages)
        with patch("subprocess.run", side_effect=[result("installed 1.0"),
                   result("config-files 1.2"), result(code=1)]) as run:
            versions = tools.apt_versions(cfg)
            self.assertEqual(versions, {"a": "1.0"})
            self.assertIn("${db:Status-Status}", run.call_args.args[0][2])
        self.assertEqual(len(tools.check_apt(cfg, versions)), 3)
        update, plain, recommended = linux.apt_commands(self.packages, versions)
        self.assertEqual(update, ["apt-get", "update"])
        self.assertIn("--no-upgrade", plain)
        self.assertIn("--no-install-recommends", plain)
        self.assertEqual(plain[-1], "b")
        self.assertNotIn("--no-install-recommends", recommended)
        self.assertEqual(recommended[-1], "c")
        self.assertNotIn("a", plain + recommended)

    def test_missing_only_and_recheck(self):
        full = {"a": "2", "b": "1", "c": "3"}
        with patch.object(tools, "apt_versions", side_effect=[{"a": "2"}, full, full]), \
                patch.object(pins, "run", return_value=result()) as run:
            linux.apt(self.report, dict(apt=self.packages))
            self.assertEqual(run.call_args_list[1], call(["dpkg", "--add-architecture", "i386"]))
            self.assertEqual([c.args[0][:2] for c in run.call_args_list[2:]],
                             [["apt-get", "update"], ["apt-get", "install"], ["apt-get", "install"]])
            for item in run.call_args_list[2:]:
                self.assertEqual(item.kwargs["env"]["DEBIAN_FRONTEND"], "noninteractive")
            self.assertEqual(self.report.problems, 0)
            run.return_value = result("i386\n")
            linux.apt(self.report, dict(apt=self.packages))
            self.assertEqual(run.call_count, 6)

    def test_check_reports_missing_but_leaves_dpkg_alone(self):
        with patch.object(tools, "apt_versions", return_value={}), \
                patch.object(pins, "run", return_value=result()) as run:
            linux.apt(self.check, dict(apt=self.packages))
            run.assert_called_once_with(["dpkg", "--print-foreign-architectures"])
            self.assertEqual(self.check.problems, 4)

    def test_replace_only_broken_or_missing_compilers(self):
        data = archive(("cc", b"new"))
        cfg = dict(compiler_dir=str(self.root), cache_dir=str(self.root / "cache"),
                   base_url="https://unused.invalid", archive=[
                       dict(file="game.tar.gz", sha256=sha(data)), dict(file="other.tar.gz")],
                   game_compiler=dict(name="game", files=[dict(path="cc", sha256=sha(b"new"))]),
                   bundle=dict(file="all.tar.gz", install=["third"]))
        for name in ("game", "other", "third"):
            (self.root / name).mkdir()
        driver = self.root / "game/cc"
        driver.write_bytes(b"old")
        self.download.side_effect = [io.BytesIO(data)]
        linux.compilers(self.check, cfg)
        self.assertEqual(self.check.problems, 1)
        self.download.assert_not_called()
        linux.compilers(self.report, cfg)
        self.assertEqual(driver.read_bytes(), b"new")
        with patch.object(tools, "install") as install:
            linux.compilers(self.report, cfg)
            install.assert_not_called()
        self.download.assert_called_once()
        (self.root / "third").rmdir()
        (self.root / "other").rmdir()
        problems, plan = linux.compiler_plan(cfg)
        self.assertEqual(len(problems), 2)
        self.assertEqual(plan["archive"], cfg["archive"][1:])
        self.assertEqual(plan["bundle"]["install"], ["third"])


class Runners(Setup):
    def test_wine(self):
        prefix = self.root / "prefix"
        with patch.object(linux, "wine_prefix", return_value=prefix), \
                patch.object(pins, "run", side_effect=lambda *a, **kw: prefix.mkdir()) as run:
            linux.wine(self.check)
            run.assert_not_called()
            linux.wine(self.report)
            linux.wine(self.report)
            run.assert_called_once_with(["wineboot", "--init"], env=dict(
                os.environ, WINEPREFIX=str(prefix), WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml="))

    def test_official_replaces_bad_binary_only_after_good_download(self):
        self.cfg["wibo"]["official_dir"] = str(self.root)
        self.cfg["runner"]["sha256"] = sha(b"runner")
        path = self.root / linux.WIBO
        path.write_bytes(b"old")
        self.download.side_effect = [io.BytesIO(b"bad"), io.BytesIO(b"runner")]
        with self.assertRaisesRegex(SystemExit, "SHA-256"):
            linux.official(self.report, self.cfg)
        self.assertEqual(path.read_bytes(), b"old")
        linux.official(self.report, self.cfg)
        linux.official(self.report, self.cfg)
        self.assertEqual(path.read_bytes(), b"runner")
        self.assertEqual(self.download.call_count, 2)

    def test_patch(self):
        self.cfg["wibo"]["patched_dir"] = str(self.root)
        binary, receipt = self.root / linux.WIBO, self.root / linux.PATCH.name
        self.assertEqual(len(linux.patch_problems(self.root)), 2)
        binary.touch()
        receipt.write_bytes(b"old")
        self.assertEqual(len(linux.patch_problems(self.root)), 1)
        with patch.dict(os.environ, GOW_JOBS="4"), patch.object(pins, "run") as run:
            linux.patched(self.check, self.cfg)
            run.assert_not_called()
            run.side_effect = lambda *a, **kw: receipt.write_bytes(linux.PATCH.read_bytes())
            linux.patched(self.report, self.cfg)
            linux.patched(self.report, self.cfg)
            run.assert_called_once_with(["sh", str(ROOT / "tools/wibo/build.sh")],
                                        env=dict(os.environ, GOW_WIBO_PREFIX=str(self.root)))
        self.assertFalse(linux.patch_problems(self.root))
        binary.unlink()
        self.assertEqual(len(linux.patch_problems(self.root)), 1)

    def test_absent_prefix_cannot_be_created_by_verification(self):
        with patch.object(linux, "wine_prefix", return_value=self.root / "missing"), \
                patch.object(pins, "run") as run:
            linux.verify_runner(self.check, ["python3"], self.cfg, None, "Wine")
            self.assertEqual(self.check.problems, 1)
            run.assert_not_called()

    def test_verification_isolated_and_continues_after_failure(self):
        with patch.dict(os.environ, GOW_WIN32_RUNNER="other", GOW_COMPILER_DIR="other"), \
                patch.object(linux, "wine_prefix", return_value=self.root), \
                patch.object(pins, "run", side_effect=[result(), result("bad", 1), result()]) as run:
            linux.verify(self.check, self.cfg)
        self.assertEqual(self.check.problems, 1)
        self.assertEqual(run.call_count, 3)
        runners = []
        for item in run.call_args_list:
            env = item.kwargs["env"]
            self.assertNotIn("GOW_COMPILER_DIR", env)
            runners.append(env.get("GOW_WIN32_RUNNER"))
            command = item.args[0]
            self.assertEqual(command[:2], ["python3", "-I"])
            self.assertTrue(command[2].endswith("tools/check_matches.py"))
            self.assertFalse(Path(command[2]).exists())
        self.assertEqual(runners, [None, *(f"{d}/wibo-x86_64" for d in self.cfg["wibo"].values())])
        self.cfg["compiler_dir"] = str(self.root)
        self.assertEqual(linux.match_env(self.cfg, None)["GOW_COMPILER_DIR"], str(self.root))


class Downloads(Setup):
    def setUp(self):
        super().setUp()
        self.codex = dict(self.cfg["codex"], dir=str(self.root))
        self.cli, self.host = self.codex["archive"]
        self.directory = self.root / self.codex["version"]
        self.link = self.root / "current"
        self.cli_data = archive((self.cli["member"], b"cli"))
        self.host_data = archive((self.host["member"], b"host"))
        self.cli["sha256"] = sha(self.cli_data)
        self.host.update(sha256=sha(self.host_data), sha256_installed=sha(b"host"))
        self.version = self.enterContext(patch.object(
            pins, "run", return_value=result(f"codex-cli {self.codex['version']}\n")))
        # The run folder on a mounted Windows drive may ignore chmod.
        # Record the requested mode there and on a native Linux filesystem.
        self.modes = []
        chmod = Path.chmod

        def record(path, mode, **kwargs):
            self.modes.append(mode)
            return chmod(path, mode, **kwargs)

        self.enterContext(patch.object(Path, "chmod", record))
        if stat.S_IMODE(self.root.stat().st_mode) == 0o777:
            self.enterContext(patch.object(stat, "S_IMODE", return_value=0o755))

    def test_version_directory_cannot_redirect_to_another_release(self):
        old = self.root / "old"
        old.mkdir()
        self.directory.symlink_to(old)
        with self.assertRaisesRegex(ValueError, "symlink"):
            linux.codex(self.report, self.codex)
        self.assertFalse(list(old.iterdir()))

    def test_good_pair_and_no_download_on_rerun(self):
        def download(url):
            self.assertFalse(self.link.is_symlink())
            if url.endswith(self.host["file"]):
                self.assertEqual((self.directory / "codex").read_bytes(), b"cli")
                return io.BytesIO(self.host_data)
            return io.BytesIO(self.cli_data)

        self.download.side_effect = download
        linux.codex(self.check, self.codex)
        self.assertEqual(self.check.problems, 3)
        self.assertFalse(self.directory.exists())
        linux.codex(self.report, self.codex)
        self.assertEqual(self.link.readlink(), self.directory)
        self.assertEqual((self.link / "codex-code-mode-host").read_bytes(), b"host")
        self.assertEqual(self.modes.count(0o755), 2)
        self.assertEqual(len(list(self.directory.iterdir())), 2)
        linux.codex(self.report, self.codex)
        self.assertEqual(self.download.call_count, 2)
        self.version.assert_called_with([str(self.directory / "codex"), "--version"], check=False)

    def test_failed_host_keeps_previous_link(self):
        old = self.root / "old"
        old.mkdir()
        self.link.symlink_to(old)
        self.host["sha256_installed"] = sha(b"other")
        self.download.side_effect = [io.BytesIO(self.cli_data), io.BytesIO(self.host_data)]
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            linux.codex(self.report, self.codex)
        self.assertEqual(self.link.resolve(), old)
        self.assertFalse((self.directory / self.host["install_as"]).exists())

    def test_refuse_bad_hash_and_wrong_cli_version(self):
        self.download.side_effect = [io.BytesIO(b"bad"), io.BytesIO(self.cli_data)]
        with self.assertRaisesRegex(SystemExit, "SHA-256"):
            linux.codex(self.report, self.codex)
        self.version.return_value = result("codex-cli wrong")
        with self.assertRaisesRegex(ValueError, "codex-cli"):
            linux.codex(self.report, self.codex)
        self.assertFalse(self.link.is_symlink())
        self.assertEqual(list(self.directory.iterdir()), [])

    def test_refuse_extra_and_traversal(self):
        for data in (archive((self.cli["member"], b"cli"), ("extra", b"bad")),
                     archive(("../escape", b"bad"))):
            self.cli["sha256"] = sha(data)
            self.download.side_effect = [io.BytesIO(data)]
            with self.assertRaisesRegex(ValueError, "expected only"):
                linux.codex(self.report, self.codex)
            self.assertFalse((self.directory / "escape").exists())
            self.assertFalse(self.link.is_symlink())

    def test_objdiff(self):
        path = self.root / "objdiff-cli"
        cfg = dict(self.cfg["objdiff"], path=str(path), sha256=sha(b"valid"))
        self.download.side_effect = [io.BytesIO(b"bad"), io.BytesIO(b"valid")]
        linux.objdiff(self.check, cfg)
        self.assertEqual(self.check.problems, 1)
        with self.assertRaisesRegex(SystemExit, "SHA-256"):
            linux.objdiff(self.report, cfg)
        self.assertFalse(path.exists())
        linux.objdiff(self.report, cfg)
        self.assertIn(0o755, self.modes)
        self.assertEqual(path.read_bytes(), b"valid")
        linux.objdiff(self.report, cfg)
        self.assertEqual(self.download.call_count, 2)


class Home(Setup):
    def test_deny_missing_created_and_never_overwritten(self):
        home, project = self.root / "home", self.root / "project"
        linux.deny_file(self.check, home, project)
        self.assertFalse(home.exists())
        self.assertEqual(self.check.problems, 1)
        linux.deny_file(self.report, home, project)
        deny = home / "deny.txt"
        self.assertEqual(deny.read_text().splitlines(), ["/mnt/c/Users", "/root/.ssh",
                         *(str(project / p) for p in ("ROM", "sdk", "reference", "backup"))])
        deny.write_text("/other\n/root/.ssh/\n")
        linux.deny_file(self.report, home, project)
        self.assertEqual(self.report.problems, 5)
        self.assertEqual(deny.read_text(), "/other\n/root/.ssh/\n")

    def test_deny_symlink_is_not_followed(self):
        (self.root / "deny.txt").symlink_to(self.root / "unrelated")
        linux.deny_file(self.report, self.root, self.root)
        self.assertEqual(self.report.problems, 1)
        self.assertIn("regular deny file", self.output.getvalue())

    def test_login_is_a_personal_step_and_status_is_private(self):
        cli = self.root / "current/codex"
        cli.parent.mkdir()
        cli.touch()
        cfg = dict(dir=str(self.root))
        with patch.dict(os.environ, WSL_DISTRO_NAME="test", OPENAI_API_KEY="private"), \
                patch.object(pins, "run", return_value=result("private", 1)) as run:
            linux.login(self.check, self.root, cfg)
            self.assertEqual(self.check.finish(), 0)
            self.assertEqual(run.call_args.args[0], [str(cli), "login", "status"])
            env = run.call_args.kwargs["env"]
            self.assertEqual(env["CODEX_HOME"], str(self.root))
            self.assertNotIn("OPENAI_API_KEY", env)
            run.return_value = result(stderr="Logged in using ChatGPT")
            linux.login(self.report, self.root, cfg)
            self.assertEqual(self.report.steps, 0)
        text = self.output.getvalue()
        self.assertIn("codex: not signed in; run wsl -d test", text)
        self.assertIn("tools/limit.sh", text)
        self.assertIn("login --device-auth", text)
        self.assertIn("setup: 0 problems, 1 step for the person", text)
        self.assertNotIn("private", text)

    def test_refuse_outside_wsl_or_nonroot(self):
        with patch.object(linux.os, "getuid", create=True) as uid, \
                patch.dict(os.environ, WSL_DISTRO_NAME=""), patch.object(linux, "apt") as apt:
            uid.return_value = 0
            self.assertEqual(linux.main([]), 1)
            uid.return_value = 1
            os.environ["WSL_DISTRO_NAME"] = "test"
            self.assertEqual(linux.main([]), 1)
            apt.assert_not_called()

    def test_check_reaches_verification_after_failures_without_installing(self):
        cfg = self.cfg
        for entry in ("codex", "objdiff", "venv"):
            cfg[entry]["dir" if entry == "codex" else "path"] = str(self.root / entry)
        cfg["m2c"]["dir"] = str(self.root / "m2c")
        cfg["wibo"] = dict(official_dir=str(self.root / "one"), patched_dir=str(self.root / "two"))
        cfg["compiler_dir"] = str(self.root)
        with patch.object(tools, "load", return_value=cfg), \
                patch.object(linux.os, "getuid", return_value=0, create=True), \
                patch.dict(os.environ, WSL_DISTRO_NAME="test", GOW_CODEX_HOME=str(self.root / "home")), \
                patch.object(linux, "wine_prefix", return_value=self.root / "prefix"), \
                patch.object(pins, "run", side_effect=OSError("no dpkg")) as run, \
                patch.object(linux, "verify") as verify:
            self.assertEqual(linux.main(["--check", "--project-dir", str(self.root)]), 1)
            verify.assert_called_once()
            run.assert_called_once()
            self.assertFalse(list(self.root.iterdir()))
            for detail in ("no dpkg", "Wine prefix", "deny.txt", "missing venv",
                           "missing compiler", "missing m2c checkout"):
                self.assertIn(detail, self.output.getvalue())


if __name__ == "__main__":
    unittest.main()
