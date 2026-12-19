"""Shared setup reporting, commands and Python environment pins."""
from dataclasses import dataclass
from http.client import HTTPException
import os
from pathlib import Path
import re
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]


@dataclass
class Report:
    check: bool
    problems: int = 0
    installed: int = 0
    steps: int = 0

    def problem(self, message):
        self.problems += 1
        print(" ".join(str(message).splitlines()))

    def added(self, thing):
        self.installed += 1
        print(f"installed {thing}")

    def step(self, name, function, *args, **kwargs):
        """One unavailable tool must not hide problems with the rest."""
        try:
            return function(self, *args, **kwargs)
        except (OSError, ValueError, HTTPException, tarfile.TarError, EOFError,
                SystemExit) as error:  # setup_toolchain.fetch refuses bad hashes with SystemExit
            self.problem(f"{name}: {error}")

    def finish(self, name="setup"):
        actions = "" if self.check else f"installed {self.installed}, "
        manual = f", {self.steps} step for the person" if self.steps else ""
        print(f"{name}: {actions}{self.problems} problems{manual}")
        return int(bool(self.problems))


def run(command, *, env=None, check=True):
    result = subprocess.run(command, capture_output=True, text=True, errors="replace", env=env)
    if check and result.returncode:
        output = (result.stderr or result.stdout).strip().splitlines()
        detail = output[-1] if output else f"exit {result.returncode}"
        raise ValueError(f"{command[0]}: {detail}")
    return result


def packages(text, *, freeze=False):
    """Parse the project's hashed requirements, or the output of pip freeze."""
    result = {}
    for line in text.splitlines():
        line = line.partition("#")[0].strip()
        if not line or line.startswith("--hash="):
            continue
        pin = line.removesuffix("\\").strip().split(" --hash=", 1)[0]
        match = re.fullmatch(r"([\w.-]+)==([^\s]+)", pin)
        if match:
            name = re.sub(r"[-_.]+", "-", match[1]).lower()
            version = match[2]
        elif freeze:
            # pip can also list editable or direct URL installs.
            name, version = line, None
        else:
            raise ValueError(f"expected name==version, got {line}")
        if name in result:
            raise ValueError(f"duplicate package {name}")
        result[name] = version
    return result


def differences(wanted, actual):
    problems = []
    for name, version in wanted.items():
        if name not in actual:
            problems.append(f"{name}=={version} missing")
        elif actual[name] != version:
            problems.append(f"{name}=={actual[name]}, expected {version}")
    for name in sorted(actual.keys() - wanted.keys()):
        problems.append(f"extra package {name}")
    return problems


def venv(report, cfg, *, windows=False):
    directory = ROOT / ".venv" if windows else Path(cfg["path"])
    python = str(directory / ("Scripts/python.exe" if windows else "bin/python"))
    version = cfg["python"]
    requirements = ROOT / cfg["requirements"]
    wanted = packages(requirements.read_text(encoding="utf-8"))
    if not directory.exists() or (directory.is_dir() and not any(directory.iterdir())):
        if report.check:
            report.problem(f"{directory}: missing venv")
            return
        launcher = ["py", f"-{version}"] if windows else ["python3"]
        run([*launcher, "-m", "venv", str(directory)])
        report.added(directory)
    got = run([python, "--version"]).stdout.strip()
    if not got.startswith(f"Python {version}."):
        report.problem(f"{directory}: {got}, expected Python {version}.x")
        if not report.check:
            return
    pip = [python, "-m", "pip"]
    freeze = [*pip, "freeze"]
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
    actual = packages(run(freeze, env=env).stdout, freeze=True)
    if not report.check and wanted.items() - actual.items():
        run([*pip, "install", "--require-hashes", "-r", str(requirements)])
        report.added(f"{directory} requirements")
        actual = packages(run(freeze).stdout, freeze=True)
    for problem in differences(wanted, actual):
        report.problem(f"{directory}: {problem}")
