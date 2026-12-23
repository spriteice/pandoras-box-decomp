"""Exercise merge checks in an isolated git worktree with tiny commands."""
from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import check_all as checks
import gitenv

# CI sets up its own compiler and decides which pushes need tests. Commit
# ranges and the PR body are properties of the GitHub event, not the tree.
CI_ONLY = ("tools/setup_toolchain.py", "tools/ci_tested.py",
           "tools/check_repo.py --commits", "tools/check_repo.py --text")


class Workflow(unittest.TestCase):
    def test_ci_checks_are_in_the_table(self):
        yaml = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        commands = [s.command.split() for s in checks.STEPS]
        scripts = re.findall(r"\b(tools/[\w./-]+\.py\b[^\n]*)", yaml)
        self.assertTrue(scripts)
        for script in scripts:
            if script.startswith(CI_ONLY):
                continue
            # The CI job summary is not a check. Keep the other mode flags.
            words = re.sub(r" --markdown \S+", "", script).split()
            self.assertTrue(any(all(word in command for word in words) for command in commands), script)

    def test_order_and_dependencies(self):
        steps = checks.STEPS
        self.assertEqual([s.name for s in steps], [
            "repo", "sources", "decls", "offsets", "addresses", "layout", "libraries",
            "split", "hashes", "pieces", "piece-fixtures", "matches", "disc", "make",
            "behaviour", "behaviour-fixtures", "refmap", "classes", "objdiff", "report", "tests"])
        self.assertEqual([s.name for s in steps if s.needs_split],
                         ["hashes", "pieces", "disc", "make", "refmap", "classes", "objdiff", "report"])


STAND_IN = r'''from pathlib import Path
import json
import sys

mode = sys.argv[1]
with Path("build/ran").open("a") as stream:
    print(mode, file=stream)
print("earlier output")
if mode == "split":
    assert not Path("asm").exists()
if mode == "fail":
    print(Path.cwd(), file=sys.stderr)
    sys.exit(1)
if mode == "dirty":
    Path("changed").touch()
if mode == "commit":
    import subprocess
    subprocess.run(["git", "commit", "--allow-empty", "-qm", "during"], check=True)
if mode in ("good", "low", "empty", "broken"):
    path = Path("build/objdiff/report.json")
    path.parent.mkdir(exist_ok=True)
    scores = {"good": [100, 100.0], "low": [100, 99.99]}.get(mode, [])
    functions = [{"fuzzy_match_percent": s} for s in scores]
    path.write_text("{" if mode == "broken" else json.dumps({"units": [{"functions": functions}]}))
print(Path.cwd() if mode == "path" else "done")
'''


def step(name, mode, needs_split=False):
    return checks.Step(name, f"python3 fake.py {mode}", needs_split)


class Run(unittest.TestCase):
    def git(self, *args):
        return gitenv.run(args, self.root, check=True, capture_output=True).stdout.decode().strip()

    def setUp(self):
        tmp = self.enterContext(TemporaryDirectory())
        self.root = Path(tmp)
        self.folder = self.root / checks.LOGS
        self.folder.mkdir(parents=True)
        (self.folder / "old.log").touch()
        (self.root / "asm").mkdir()
        (self.root / "asm/old").touch()
        (self.root / ".gitignore").write_text("asm/\nbuild/\n")
        (self.root / "fake.py").write_text(STAND_IN)
        self.enterContext(patch.dict(os.environ, GOW_LOCK_HELD="test"))
        for key in gitenv.GIT_LOCATION_VARS:
            os.environ.pop(key, None)
        self.git("init", "-q")
        self.git("config", "user.name", "Fixture")
        self.git("config", "user.email", "fixture@example.invalid")
        self.git("add", ".")
        self.git("commit", "-qm", "fixture")
        self.head = self.git("rev-parse", "HEAD")
        self.enterContext(patch.object(checks, "ROOT", self.root))
        self.enterContext(patch.object(checks.os, "sched_getaffinity", return_value={0, 1}))
        self.steps = (step("split", "split"), step("first", "path", True), step("last", "last"))

    def invoke(self, *args, expected=1):
        with patch.object(checks, "STEPS", self.steps), redirect_stdout(StringIO()) as out:
            result = checks.main(list(args))
        self.assertEqual(result, expected, out.getvalue())
        return out.getvalue()

    def ran(self):
        return (self.root / "build/ran").read_text().splitlines()

    def test_pass_and_log(self):
        summary = self.invoke(expected=0)
        self.assertEqual(self.ran(), ["split", "path", "last"])
        self.assertFalse((self.folder / "old.log").exists())
        self.assertEqual(summary, (self.folder / "summary.md").read_text())
        self.assertIn(self.head, summary)
        self.assertIn("UTC", summary)
        self.assertEqual(summary.count("| passed |"), 3)
        self.assertIn("done", summary)
        self.assertNotIn("earlier", summary)
        self.assertNotIn(str(self.root), summary)
        self.assertIn(str(self.root), (self.folder / "02-first.log").read_text())
        self.assertNotIn("private", checks.public(r"output=C:\private\dir"))
        self.assertNotIn("private", checks.public("output='/private/dir'"))

    def test_failure(self):
        self.steps = (self.steps[0], step("first", "fail"), self.steps[2])
        summary = self.invoke()
        self.assertEqual(self.ran(), ["split", "fail", "last"])
        self.assertIn("build/check_all/02-first.log", summary)
        self.assertNotIn(str(self.root), summary)
        self.assertIn(str(self.root), (self.folder / "02-first.log").read_text())

    def test_split_failure(self):
        self.steps = (step("split", "fail"), *self.steps[1:])
        self.assertIn("not run", self.invoke())
        self.assertEqual(self.ran(), ["fail", "last"])

    def test_dirty_and_draft(self):
        path = self.root / "untracked"
        path.touch()
        self.assertIn("--draft", self.invoke())
        self.git("add", "untracked")
        self.assertIn("--draft", self.invoke())
        self.git("reset", "-q", "HEAD", "--", "untracked")
        path.unlink()
        (self.root / ".gitignore").write_text("asm/\nbuild/\nother/\n")
        self.assertIn("--draft", self.invoke())
        self.assertTrue((self.root / "asm/old").exists())
        self.assertFalse((self.root / "build/ran").exists())
        self.assertIn("Draft checks", self.invoke("--draft", expected=0))

    def test_commit_during_run(self):
        self.steps = (step("change", "commit"),)
        summary = self.invoke()
        self.assertIn("Final HEAD", summary)
        self.assertIn("build/check_all/git.log", summary)
        self.assertIn("changed", (self.folder / "git.log").read_text())
        self.assertNotEqual(self.head, self.git("rev-parse", "HEAD"))

    def test_worktree_changed(self):
        self.steps = (step("change", "dirty"),)
        self.assertIn("Final HEAD", self.invoke())

    def test_lock_and_processors(self):
        with patch.object(checks.os, "sched_getaffinity", return_value={0, 1, 2}):
            self.assertIn("two processors", self.invoke())
        del os.environ["GOW_LOCK_HELD"]
        self.assertIn("limit.sh", self.invoke("--draft"))
        self.assertFalse((self.root / "build/ran").exists())

    def test_objdiff(self):
        for mode in ("good", "missing", "low", "empty", "broken"):
            with self.subTest(mode=mode):
                self.steps = (step("report", mode),)
                summary = self.invoke(expected=0 if mode == "good" else 1)
                if mode == "good":
                    self.assertIn("2 functions scored 100%", summary)
                else:
                    self.assertIn("01-report.log", summary)
