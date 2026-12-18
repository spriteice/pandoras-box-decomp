"""Tests for tools/ci_tested.py: when a push to main may skip repeated jobs."""
import io
import os
import sys
import tempfile
import unittest
import urllib.error
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import ci_tested  # noqa: E402

REPO = "owner/repo"
MERGE = "m" * 40
HEAD = "h" * 40
TREE = "t" * 40
OTHER_TREE = "o" * 40
RUNS = (f"/repos/{REPO}/actions/workflows/ci.yml/runs"
        f"?head_sha={HEAD}&event=push&status=success&per_page=100")


def fake_api(head_tree=TREE, merge_commit=MERGE, merged=True, runs=None):
    pages = {
        f"/repos/{REPO}/git/commits/{MERGE}": {"tree": {"sha": TREE}},
        f"/repos/{REPO}/git/commits/{HEAD}": {"tree": {"sha": head_tree}},
        f"/repos/{REPO}/commits/{MERGE}/pulls": [{
            "number": 7, "merged_at": "2026-12-18T12:00:00Z" if merged else None,
            "merge_commit_sha": merge_commit, "head": {"sha": HEAD},
        }],
        RUNS: {"workflow_runs": runs if runs is not None else [
            {"id": 1, "head_sha": HEAD, "conclusion": "success"}]},
    }
    return pages.__getitem__


class Decide(unittest.TestCase):
    def skip(self, api):
        return ci_tested.decide(api, REPO, MERGE, "ci.yml")[0]

    def test_same_tree_and_passed_run_skips(self):
        self.assertTrue(self.skip(fake_api()))

    def test_tree_differs_runs(self):
        # The branch was behind main: the merge holds code CI never saw.
        self.assertFalse(self.skip(fake_api(head_tree=OTHER_TREE)))

    def test_no_passed_run_runs(self):
        self.assertFalse(self.skip(fake_api(runs=[])))

    def test_failed_run_runs(self):
        runs = [{"id": 1, "head_sha": HEAD, "conclusion": "failure"}]
        self.assertFalse(self.skip(fake_api(runs=runs)))

    def test_run_on_another_commit_runs(self):
        runs = [{"id": 1, "head_sha": "x" * 40, "conclusion": "success"}]
        self.assertFalse(self.skip(fake_api(runs=runs)))

    def test_unmerged_pr_runs(self):
        self.assertFalse(self.skip(fake_api(merged=False)))

    def test_pr_merged_as_another_commit_runs(self):
        # A direct push that merely contains a PR's commits is not its merge.
        self.assertFalse(self.skip(fake_api(merge_commit="x" * 40)))

    def test_direct_push_runs(self):
        api = fake_api()
        pages = {f"/repos/{REPO}/commits/{MERGE}/pulls": []}
        self.assertFalse(self.skip(lambda p: pages[p] if p in pages else api(p)))


class Main(unittest.TestCase):
    def run_main(self, api):
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "output")
            env = {"GITHUB_REPOSITORY": REPO, "GITHUB_SHA": MERGE,
                   "GITHUB_WORKFLOW_REF": f"{REPO}/.github/workflows/ci.yml@refs/heads/main",
                   "GITHUB_OUTPUT": out}
            with mock.patch("sys.stdout", io.StringIO()) as stdout:
                self.assertEqual(ci_tested.main(env, api), 0)
            with open(out, encoding="utf-8") as f:
                return f.read(), stdout.getvalue()

    def test_writes_skip_true(self):
        self.assertEqual(self.run_main(fake_api())[0], "skip=true\n")

    def test_writes_skip_false(self):
        self.assertEqual(self.run_main(fake_api(runs=[]))[0], "skip=false\n")

    def test_api_error_runs_every_job_with_a_warning(self):
        def api(path):
            raise urllib.error.HTTPError(path, 502, "Bad Gateway", {}, None)
        output, printed = self.run_main(api)
        self.assertEqual(output, "skip=false\n")
        self.assertIn("::warning::", printed)

    def test_other_errors_fail(self):
        def api(path):
            raise KeyError(path)
        with self.assertRaises(KeyError):
            self.run_main(api)

    def test_workflow_file_from_ref(self):
        self.assertEqual(ci_tested.workflow_file(
            "owner/repo/.github/workflows/ci.yml@refs/pull/3/merge"), "ci.yml")


if __name__ == "__main__":
    unittest.main()
