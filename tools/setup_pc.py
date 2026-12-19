#!/usr/bin/env python3
"""Create or check the project's WSL distro, Windows venv and guard hook."""
import argparse
import codecs
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

if __name__ == "__main__":
    sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import gitenv
import pins
import setup_toolchain

LIMIT = ["env", "GOW_CPUS=0-3", "GOW_JOBS=4", "sh", "tools/limit.sh"]
HOOKS = ".githooks"
MISSING_COMMAND_CODES = (1, 127)  # command -v in bash and dash


def decode(data):
    """WSL_UTF8 is ignored by some versions of wsl.exe."""
    if data.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)):
        return data.decode("utf-16", errors="replace").rstrip("\0")
    if b"\0" in data[1::2]:
        if len(data) % 2:
            data += b"\0"
        return data.decode("utf-16-le", errors="replace").rstrip("\0")
    return data.decode("utf-8-sig", errors="replace").rstrip("\0")


def project_dir(checkout):
    parent = PureWindowsPath(checkout).parent
    return parent.parent if parent.name.lower() == "worktrees" else parent


def translate(path):
    translated = gitenv.windows_to_wsl(str(path))
    if not translated:
        raise ValueError("--project-dir must be on a Windows drive")
    return translated


def validate_name(name):
    if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", name):
        raise ValueError(f"invalid distro name {name!r}")


def wsl_command(name=None, *, location=None, image=None, command=None):
    """The only host operations are enumeration and a WSL 2 import."""
    if name is None:
        return ["wsl", "--list", "--quiet"]
    validate_name(name)
    if command is None:
        if not location or not image:
            raise ValueError("import requires a location and an image")
        return ["wsl", "--import", name, str(location), str(image), "--version", "2"]
    return ["wsl", "-d", name, "-u", "root", "--cd", str(ROOT), "--", *LIMIT, *command]


def wsl(*args, check=True, stream=False, **kwargs):
    """stream=True passes the output through as it comes, for the long distro run."""
    result = subprocess.run(wsl_command(*args, **kwargs), capture_output=not stream,
                            env=dict(os.environ, WSL_UTF8="1"))
    if stream:
        if check and result.returncode:
            raise ValueError(f"wsl exited {result.returncode}")
        return result
    result.stdout = decode(result.stdout)
    result.stderr = decode(result.stderr)
    if check and result.returncode:
        raise ValueError(result.stderr.strip() or result.stdout.strip()
                         or f"wsl exited {result.returncode}")
    return result


def import_image(name, location, image, distro):
    got = setup_toolchain.sha256_file(image)
    if got != distro["image_sha256"]:
        raise ValueError(f"{image}: SHA-256 {got} differs from config")
    location.parent.mkdir(parents=True, exist_ok=True)
    wsl(name, location=location, image=image)


def ensure_distro(report, args, distro):
    validate_name(args.distro)
    names = wsl().stdout.splitlines()
    if args.distro.casefold() in {n.strip().casefold() for n in names}:
        return True
    if report.check:
        report.problem(f"{args.distro}: missing distro")
        return False
    if not args.location:
        raise ValueError(f"{args.distro} is missing, give --location DIR")
    location = args.location.absolute()
    if location.exists() and (not location.is_dir() or any(location.iterdir())):
        raise ValueError(f"{location}: --location must be absent or empty")
    if args.image:
        import_image(args.distro, location, args.image.absolute(), distro)
    else:
        cache = Path(tempfile.gettempdir()) / "gow-setup"
        cache.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            image = Path(tmp) / distro["image_url"].rsplit("/", 1)[-1]
            with urllib.request.urlopen(distro["image_url"]) as source, image.open("wb") as out:
                shutil.copyfileobj(source, out)
            import_image(args.distro, location, image, distro)
    report.added(f"WSL 2 distro {args.distro}")
    return True


def setup_linux(report, args, distro, project):
    def inside(*command, check=True, stream=False):
        return wsl(args.distro, command=command, check=check, stream=stream)

    release = inside("cat", "/etc/os-release").stdout
    version = next((line.split("=", 1)[1].strip().strip("\"'")
                    for line in release.splitlines() if line.startswith("VERSION_ID=")), None)
    if version != distro["version_id"]:
        raise ValueError(f"VERSION_ID {version}, expected {distro['version_id']}")
    probe = inside("sh", "-c", "command -v python3", check=False)
    if probe.returncode:
        if probe.returncode not in MISSING_COMMAND_CODES or probe.stderr.strip():
            raise ValueError(f"python3 probe failed (exit {probe.returncode}): {probe.stderr.strip()}")
        if report.check:
            raise ValueError("missing python3")
        apt = ["env", "DEBIAN_FRONTEND=noninteractive", "LC_ALL=C", "apt-get"]
        install = ["install", "-y", "--no-install-recommends", "python3"]
        inside(*apt, "update")
        inside(*apt, *install)
        report.added("distro python3")
    # Unbuffered and not captured: the distro run takes up to an hour, and its
    # lines (ending in its own "setup: ..." summary) show as each step ends.
    command = ["python3", "-I", "-u", "tools/setup_distro.py"]
    if report.check:
        command.append("--check")
    sys.stdout.flush()
    result = inside(*command, "--project-dir", project, check=False, stream=True)
    if result.returncode:
        report.problem(f"{args.distro}: setup_distro.py exited {result.returncode}")


def setup(report, args, cfg):
    project = args.project_dir.resolve() if args.project_dir else project_dir(ROOT)
    project = translate(project)
    distro = cfg["distro"]
    if not ensure_distro(report, args, distro):
        return
    report.step(args.distro, setup_linux, args, distro, project)
    report.step("Windows venv", pins.venv, cfg["venv"], windows=True)
    report.step("guard hook", guard)
    print("Person: check both auto-mode entries in docs/pc.md (Auto mode).")


def guard(report):
    git = Path(os.environ.get("ProgramFiles", os.sep)) / "Git/cmd/git.exe"
    command = [str(git) if git.is_file() else "git", "-C", str(ROOT), "config", "core.hooksPath"]
    env = gitenv.env_for(ROOT, native=True)
    result = pins.run(command, env=env, check=False)
    if result.returncode not in (0, 1):
        raise ValueError(result.stderr.strip() or "git config failed")
    if result.returncode or result.stdout.strip() != HOOKS:
        if report.check:
            report.problem(f"core.hooksPath must be {HOOKS}")
        else:
            pins.run([*command, HOOKS], env=env)
            report.added("guard hook")


def main(argv=None):
    cfg = setup_toolchain.load()
    distro = cfg["distro"]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--distro", default=distro["name"])
    parser.add_argument("--location", type=Path)
    parser.add_argument("--image", type=Path)
    parser.add_argument("--project-dir", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args(argv)
    report = pins.Report(args.check)
    if os.name != "nt":
        report.problem("run setup_pc.py on Windows")
    else:
        report.step("WSL", setup, args, cfg)
    return report.finish("setup_pc")


if __name__ == "__main__":
    sys.exit(main())
