#!/usr/bin/env python3
"""Install or check the project's tools as root in its WSL distro under tools/limit.sh."""
import argparse
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile

if __name__ == "__main__":
    sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from codex import gpt_task
import gitenv
import pins
import setup_toolchain as toolchain

ARCH = "i386"
WIBO = "wibo-x86_64"
PATCH = ROOT / "tools/wibo/no-dump.patch"
BUILD_WIBO = ROOT / "tools/wibo/build.sh"
EXECUTABLE = 0o755
PROJECT_FOLDERS = ("ROM", "sdk", "reference", "backup")
DISTRO_VAR = "WSL_DISTRO_NAME"


def apt_commands(packages, installed):
    commands = []
    for recommends in (False, True):
        missing = [p["package"] for p in packages if p["package"] not in installed
                   and p.get("recommends", False) == recommends]
        if missing:
            options = [] if recommends else ["--no-install-recommends"]
            commands.append(["apt-get", "install", "-y", "--no-upgrade", "--no-remove",
                             *options, *missing])
    return [["apt-get", "update"], *commands] if commands else []


def apt(report, cfg):
    query = ["dpkg", "--print-foreign-architectures"]
    if ARCH not in pins.run(query).stdout.split():
        if report.check:
            report.problem(f"missing architecture {ARCH}")
        else:
            pins.run(["dpkg", "--add-architecture", ARCH])
            report.added(f"architecture {ARCH}")
    versions = toolchain.apt_versions(cfg)
    commands = apt_commands(cfg["apt"], versions)
    if commands and not report.check:
        env = dict(os.environ, DEBIAN_FRONTEND="noninteractive", LC_ALL="C")
        # Only missing packages are named. apt may still upgrade installed
        # libraries they need (libc6 for libc6:i386 on an older image); a rerun
        # with nothing missing runs no apt command at all.
        for command in commands:
            pins.run(command, env=env)
        after = toolchain.apt_versions(cfg)
        for name in sorted(after.keys() - versions.keys()):
            report.added(name)
        versions = after
    for problem in toolchain.check_apt(cfg, versions):
        report.problem(problem)


def compiler_plan(cfg):
    """Give install() only the directories it should replace."""
    root = Path(cfg["compiler_dir"])
    problems = toolchain.check_compiler(cfg)
    broken = cfg["game_compiler"]["name"] if problems else None
    archives = []
    for entry in cfg["archive"]:
        name = entry["file"].split(".tar.")[0]
        if name == broken or not (root / name).is_dir():
            archives.append(entry)
            if name != broken:
                problems.append(f"{name}: missing compiler directory")
    bundle = [n for n in cfg["bundle"]["install"] if not (root / n).is_dir()]
    problems.extend(f"{n}: missing compiler directory" for n in bundle)
    return problems, dict(cfg, archive=archives, bundle=dict(cfg["bundle"], install=bundle))


def compilers(report, cfg):
    problems, plan = compiler_plan(cfg)
    if problems and not report.check:
        with redirect_stdout(io.StringIO()):
            toolchain.install(plan)
        for entry in plan["archive"]:
            report.added(entry["file"].split(".tar.")[0])
        for name in plan["bundle"]["install"]:
            report.added(name)
        problems, _ = compiler_plan(cfg)
    for problem in problems:
        report.problem(problem)


def wine_prefix():
    makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
    match = re.search(r"^export WINEPREFIX\s*:=\s*(/\S+)$", makefile, re.MULTILINE)
    if not match:
        raise ValueError("cannot read WINEPREFIX from Makefile")
    return Path(match[1])


def wine(report):
    prefix = wine_prefix()
    if prefix.is_dir():
        return
    if not report.check:
        env = dict(os.environ, WINEPREFIX=str(prefix), WINEDEBUG="-all",
                   WINEDLLOVERRIDES="mscoree,mshtml=")
        pins.run(["wineboot", "--init"], env=env)
        if prefix.is_dir():
            report.added(prefix)
            return
    report.problem(f"{prefix}: missing Wine prefix")


def pinned(path, sha256):
    return path.is_file() and toolchain.sha256_file(path) == sha256


def official(report, cfg):
    directory = Path(cfg["wibo"]["official_dir"])
    binary = directory / WIBO
    if pinned(binary, cfg["runner"]["sha256"]):
        return
    if report.check:
        report.problem(f"{binary}: missing or SHA-256 differs")
        return
    # fetch() treats the destination as a cache and rejects a stale file.
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        with redirect_stdout(io.StringIO()):
            toolchain.install_runner(cfg, tmp)
        (Path(tmp) / WIBO).replace(binary)
    report.added(binary)


def patch_problems(directory):
    binary, patch = directory / WIBO, directory / PATCH.name
    problems = []
    if not binary.is_file():
        problems.append(f"{binary}: missing")
    if not patch.is_file() or patch.read_bytes() != PATCH.read_bytes():
        problems.append(f"{patch}: missing or differs")
    return problems


def patched(report, cfg):
    directory = Path(cfg["wibo"]["patched_dir"])
    problems = patch_problems(directory)
    if problems and not report.check:
        pins.run(["sh", str(BUILD_WIBO)], env=dict(os.environ, GOW_WIBO_PREFIX=str(directory)))
        problems = patch_problems(directory)
        if not problems:
            report.added(directory / WIBO)
    for problem in problems:
        report.problem(problem)


def binary_problems(path, sha256=None, version=None):
    if not path.is_file() or path.is_symlink():
        return [f"{path}: expected regular file"]
    problems = []
    if stat.S_IMODE(path.stat().st_mode) != EXECUTABLE:
        problems.append(f"{path}: expected mode 755")
    if sha256 and not pinned(path, sha256):
        problems.append(f"{path}: SHA-256 differs")
    if version:
        try:
            result = pins.run([str(path), "--version"], check=False)
            if result.returncode or result.stdout.strip() != f"codex-cli {version}":
                problems.append(f"{path}: expected codex-cli {version}")
        except OSError as error:
            problems.append(f"{path}: {error}")
    return problems


def extract_codex(cfg, entry, tmp):
    archive = toolchain.fetch(dict(cfg, cache_dir=tmp), entry)
    with tarfile.open(archive) as tar:
        members = tar.getmembers()
        if (len(members) != 1 or not members[0].isreg() or
                members[0].name != entry["member"] or Path(members[0].name).name != members[0].name):
            raise ValueError(f"{entry['file']}: expected only {entry['member']}")
        tar.extract(members[0], tmp, filter="data")
    path = tmp / entry["member"]
    path.chmod(EXECUTABLE)
    return path


def codex(report, cfg):
    base = Path(cfg["dir"])
    directory = base / cfg["version"]
    current = base / "current"
    if directory.is_symlink():
        raise ValueError(f"{directory}: expected a version directory, found a symlink")
    for entry in cfg["archive"]:
        path = directory / entry["install_as"]
        sha = entry.get("sha256_installed")
        version = None if sha else cfg["version"]
        problems = binary_problems(path, sha, version)
        if problems and not report.check:
            directory.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=directory) as tmp:
                candidate = extract_codex(cfg, entry, Path(tmp))
                errors = binary_problems(candidate, sha, version)
                if errors:
                    raise ValueError(", ".join(errors))
                candidate.replace(path)
            report.added(path)
        else:
            for problem in problems:
                report.problem(problem)
    if current.is_symlink() and os.path.realpath(current) == os.path.realpath(directory):
        return
    if report.check:
        report.problem(f"{current}: expected symlink to {directory}")
    else:
        with tempfile.TemporaryDirectory(dir=base) as tmp:
            link = Path(tmp) / "current"
            link.symlink_to(directory)
            link.replace(current)
        report.added(current)


def m2c_path(cfg):
    if not re.fullmatch("[0-9a-f]{40}", cfg["commit"]):
        raise ValueError("expected a full m2c commit")
    return Path(cfg["dir"]) / cfg["commit"]


def m2c_problem(path, commit):
    """Check only this checkout, even from a worktree or a git hook."""
    if (path.is_symlink() or not (path / ".git").is_dir()
            or not (path / "m2c.py").is_file()):
        return f"{path}: missing m2c checkout"
    env = gitenv.env_for(path)
    git = ["git", "--no-optional-locks", "-C", str(path)]
    head = pins.run([*git, "rev-parse", "--verify", "HEAD"], env=env, check=False)
    if head.returncode or head.stdout.strip() != commit:
        return f"{path}: expected HEAD {commit}, got {(head.stderr or head.stdout).strip()}"
    status = pins.run([*git, "status", "--porcelain", "--ignored", "--untracked-files=all",
                       "--ignore-submodules=none"], env=env)
    if status.stdout:
        return f"{path}: changed m2c checkout ({status.stdout.splitlines()[0]})"


def m2c(report, cfg):
    path = m2c_path(cfg)
    problem = m2c_problem(path, cfg["commit"])
    if not problem:
        return
    if report.check:
        report.problem(problem)
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        candidate = Path(tmp) / "new"
        candidate.mkdir()
        git = ["git", "-C", str(candidate)]
        env = gitenv.env_for(candidate)
        pins.run([*git, "init", "-q"], env=env)
        pins.run([*git, "fetch", "--depth=1", "--no-tags", cfg["url"], cfg["commit"]], env=env)
        pins.run([*git, "checkout", "--detach", "FETCH_HEAD"], env=env)
        if error := m2c_problem(candidate, cfg["commit"]):
            raise ValueError(error)
        old = Path(tmp) / "old"
        if path.exists() or path.is_symlink():
            path.rename(old)
        try:
            candidate.rename(path)
        except OSError:
            if old.exists() or old.is_symlink():
                old.rename(path)
            raise
    report.added(path)


def objdiff(report, cfg):
    path = Path(cfg["path"])
    problems = binary_problems(path, cfg["sha256"])
    if problems and not report.check:
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
            candidate = Path(toolchain.fetch({"cache_dir": tmp}, dict(cfg, file=path.name)))
            candidate.chmod(EXECUTABLE)
            candidate.replace(path)
        report.added(path)
    else:
        for problem in problems:
            report.problem(problem)


def deny_file(report, home, project):
    path = home / gpt_task.DENY_FILE
    required = ["/mnt/c/Users", "/root/.ssh"]
    if project:
        required.extend(str(project / name) for name in PROJECT_FOLDERS)
    if path.is_symlink():
        report.problem(f"{path}: expected a regular deny file")
        return
    if not path.exists():
        if report.check or not project:
            report.problem(f"{path}: missing (give --project-dir to create it)")
            return
        home.mkdir(parents=True, exist_ok=True, mode=0o700)
        with path.open("x", encoding="utf-8") as f:
            f.writelines(entry + "\n" for entry in required)
        report.added(path)
        return
    entries = set()
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if not os.path.isabs(line):
            report.problem(f"{path}:{number}: expected absolute path")
        entries.add(os.path.normpath(line))
    for entry in required:
        if entry not in entries:
            report.problem(f"{path}: missing {entry}")


def login(report, home, cfg):
    cli = Path(cfg["dir"]) / "current/codex"
    if not cli.is_file() or cli.is_symlink():
        return  # The Codex step reports a missing CLI or link.
    if home.is_dir():
        env = {k: v for k, v in os.environ.items() if k.upper() not in gpt_task.API_KEY_VARS}
        status = pins.run([str(cli), "login", "status"],
                          env=dict(env, CODEX_HOME=str(home)), check=False)
        if gpt_task.signed_in_with_chatgpt(status.stdout + status.stderr, status.returncode):
            return
    command = ["wsl", "-d", os.environ[DISTRO_VAR], "-u", "root", "--", "sh", "tools/limit.sh",
               "env", f"CODEX_HOME={home}", str(cli), "login", "--device-auth"]
    print(f"codex: not signed in; run {subprocess.list2cmdline(command)}")
    report.steps += 1


def match_env(cfg, runner):
    env = os.environ.copy()
    env.pop("GOW_WIN32_RUNNER", None)
    env.pop("GOW_COMPILER_DIR", None)
    if runner:
        env["GOW_WIN32_RUNNER"] = str(runner)
    if cfg["compiler_dir"] != toolchain.load()["compiler_dir"]:
        env["GOW_COMPILER_DIR"] = cfg["compiler_dir"]
    return env


def verify_runner(report, command, cfg, runner, name):
    if not runner and not wine_prefix().is_dir():
        # Wine would initialise this prefix even in --check mode.
        report.problem(f"{name}: cannot verify without Wine prefix")
        return
    result = pins.run(command, env=match_env(cfg, runner), check=False)
    if result.returncode:
        lines = (result.stderr or result.stdout).strip().splitlines()
        detail = lines[0] if lines else f"exit {result.returncode}"
        report.problem(f"{name}: check_matches failed: {detail}")
    else:
        print(f"{name}: check_matches passed")


def verify(report, cfg):
    runners = [("Wine", None),
               ("official wibo", Path(cfg["wibo"]["official_dir"]) / WIBO),
               ("patched wibo", Path(cfg["wibo"]["patched_dir"]) / WIBO)]
    # check_matches writes below its script's repository root. Use a disposable
    # root so even a check leaves the checkout's previous objects untouched.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name in ("src", "include", "config"):
            (root / name).symlink_to(ROOT / name)
        (root / "tools").mkdir()
        for module in (ROOT / "tools").glob("*.py"):
            shutil.copyfile(module, root / "tools" / module.name)
        command = ["python3", "-I", str(root / "tools/check_matches.py")]
        for name, runner in runners:
            report.step(name, verify_runner, command, cfg, runner, name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--project-dir", type=Path)
    args = parser.parse_args(argv)
    report = pins.Report(args.check)
    if not os.environ.get(DISTRO_VAR) or not hasattr(os, "getuid") or os.getuid() != 0:
        report.problem("run setup_distro.py as root inside WSL")
        return report.finish()
    cfg = toolchain.load()
    home = Path(os.environ.get(gpt_task.CODEX_HOME_VAR, gpt_task.DEFAULT_CODEX_HOME))
    report.step("apt", apt, cfg)
    report.step("compilers", compilers, cfg)
    report.step("Wine", wine)
    report.step("official wibo", official, cfg)
    report.step("patched wibo", patched, cfg)
    report.step("Codex", codex, cfg["codex"])
    report.step("objdiff", objdiff, cfg["objdiff"])
    report.step("m2c", m2c, cfg["m2c"])
    report.step("venv", pins.venv, cfg["venv"])
    report.step("deny list", deny_file, home, args.project_dir.resolve() if args.project_dir else None)
    report.step("Codex sign-in", login, home, cfg["codex"])
    report.step("verification", verify, cfg)
    return report.finish()


if __name__ == "__main__":
    sys.exit(main())
