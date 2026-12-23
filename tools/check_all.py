#!/usr/bin/env python3
"""Run the PC merge checks under one tools/limit.sh lock."""
import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import gitenv
import proc
import setup_toolchain

LOGS = Path("build/check_all")
REPORT = Path("build/objdiff/report.json")


@dataclass(frozen=True)
class Step:
    name: str
    command: str
    needs_split: bool = False


# A build compile can include assembly. SKIP_ASM and fixtures work without it.
STEPS = (
    Step("repo", "python3 tools/check_repo.py"),
    Step("sources", "python3 tools/check_sources.py"),
    Step("decls", "python3 tools/check_decls.py"),
    Step("offsets", "python3 tools/check_offsets.py"),
    Step("addresses", "python3 tools/check_addresses.py"),
    Step("layout", "python3 tools/check_layout.py"),
    Step("libraries", "python3 tools/libid.py --check"),
    Step("split", "venv-python -m splat split config/SCUS_973.99.yaml"),
    Step("hashes", "python3 tools/hash_functions.py --check", True),
    Step("pieces", "python3 tools/unit_pieces.py --check", True),
    Step("piece-fixtures", "python3 tools/unit_pieces.py --fixtures"),
    Step("matches", "python3 tools/check_matches.py"),
    Step("disc", "python3 tools/check_matches.py --disc --status check", True),
    Step("make", "make", True),
    Step("behaviour", "python3 tools/check_behaviour.py --all"),
    Step("behaviour-fixtures", "python3 tools/check_behaviour.py --fixtures"),
    Step("refmap", "python3 tools/refmap.py --objects", True),
    Step("classes", "python3 tools/classes.py --check", True),
    Step("objdiff", "make objdiff", True),
    Step("report", f"objdiff-cli report generate -p . -o {REPORT.as_posix()}", True),
    Step("tests", "python3 -m unittest discover -s tests -t ."),
)


def snapshot(root):
    def git(*args):
        return gitenv.run(args, root, check=True, capture_output=True).stdout

    head = git("rev-parse", "--verify", "HEAD").decode().strip()
    status = git("status", "--porcelain=v1", "-z", "--untracked-files=all")
    return head, status


def judge(path):
    report = json.loads(path.read_text(encoding="utf-8"))
    scores = [f["fuzzy_match_percent"] for unit in report["units"] for f in unit["functions"]]
    if not scores:
        raise ValueError("objdiff report has no functions")
    bad = sum(score != 100 for score in scores)
    if bad:
        raise ValueError(f"{bad} of {len(scores)} functions did not score 100%")
    return f"{len(scores)} functions scored 100%"


def public(line):
    # Even a passing tool can print a local filename. Drop the entire line
    # when it contains a rooted path, including paths inside quotes or URLs.
    if re.search(r"(?<![\w.])/|[A-Za-z]:[/\\]|\\", line):
        return "[path omitted]"
    return line.replace("|", r"\|").replace("`", "'")


def execute(root, step, log, programs):
    output = ""
    passed = False
    try:
        args = shlex.split(step.command)
        args[0] = programs.get(args[0], args[0])
        if step.name == "split" and (root / "asm").exists():
            shutil.rmtree(root / "asm")
        if step.name == "report":
            (root / REPORT).unlink(missing_ok=True)
        result = proc.run(args, cwd=root, merge=True)
        output = result.stdout
        if result.returncode:
            output += f"\nexit status {result.returncode}\n"
        else:
            if step.name == "report":
                output += "\n" + judge(root / REPORT) + "\n"
            passed = True
    except (OSError, ValueError, KeyError, TypeError) as error:
        output += f"\n{error}\n"
    (root / log).write_text(output, encoding="utf-8")
    last = output.rstrip().splitlines()
    return passed, public(last[-1]) if passed and last else ""


def utc():
    return datetime.now(timezone.utc).isoformat(timespec="seconds")


def run(root, draft, steps, programs):
    started = utc()
    head, status = snapshot(root)
    if status and not draft:
        raise ValueError("dirty worktree: commit changes first or use --draft")
    folder = root / LOGS
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    rows = []
    split_ok = False
    failures = 0
    for number, step in enumerate(steps, 1):
        log = LOGS / f"{number:02}-{step.name}.log"
        before = time.monotonic()
        if step.needs_split and not split_ok:
            state, detail = "not run", "split failed"
            (root / log).write_text(detail + "\n", encoding="utf-8")
        else:
            passed, last = execute(root, step, log, programs)
            if step.name == "split":
                split_ok = passed
            state, detail = ("passed", last) if passed else ("failed", f"`{log.as_posix()}`")
        elapsed = time.monotonic() - before
        failures += state != "passed"
        rows.append(f"| `{public(step.command)}` | {state} | {elapsed:.2f} | {detail} |")

    before = time.monotonic()
    try:
        if snapshot(root) != (head, status):
            raise ValueError("HEAD or git status changed during the run")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        log = LOGS / "git.log"
        (root / log).write_text(str(error) + "\n", encoding="utf-8")
        elapsed = time.monotonic() - before
        rows.append(f"| Final HEAD and worktree status | failed | {elapsed:.2f} | `{log.as_posix()}` |")
        failures += 1
    title = "Draft checks (prove nothing about a commit)" if draft else "Merge checks"
    summary = "\n".join([
        f"## {title}", "", f"HEAD `{head}`  ", f"Started {started} UTC  ", f"Ended {utc()} UTC", "",
        "| Command | Result | Seconds | Last line or log |", "|---|---|---:|---|", *rows,
        "", f"{failures} problems", "",
    ])
    (folder / "summary.md").write_text(summary, encoding="utf-8")
    print(summary, end="")
    return int(bool(failures))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--draft", action="store_true", help="allow local changes without certifying HEAD")
    args = parser.parse_args(argv)
    try:
        if not os.environ.get("GOW_LOCK_HELD"):
            raise ValueError("start with sh tools/limit.sh python3 tools/check_all.py")
        if len(os.sched_getaffinity(0)) > 2:
            raise ValueError("use the default two processors for the byte match")
        config = setup_toolchain.load()
        programs = {"venv-python": str(Path(config["venv"]["path"]) / "bin/python"),
                    "objdiff-cli": config["objdiff"]["path"]}
        return run(ROOT, args.draft, STEPS, programs)
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
        print(f"check_all: {error}\n1 problem")
        return 1


if __name__ == "__main__":
    sys.exit(main())
