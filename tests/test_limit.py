"""Tests for tools/limit.sh: the processor cap and one check at a time."""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIMIT = os.path.join(ROOT, "tools", "limit.sh")
HAVE_TOOLS = all(shutil.which(t) for t in ("sh", "flock", "taskset", "nproc"))


@unittest.skipUnless(HAVE_TOOLS, "needs sh, flock, taskset and nproc (Linux)")
class Limit(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.env = dict(os.environ, GOW_LOCK=os.path.join(self.tmp.name, "lock"))
        self.env.pop("GOW_CPUS", None)
        self.env.pop("GOW_JOBS", None)

    def tearDown(self):
        self.tmp.cleanup()

    def run_limited(self, *cmd, **env):
        return subprocess.run(["sh", LIMIT, *cmd], env=dict(self.env, **env),
                              capture_output=True, text=True)

    def test_defaults_two_processors_two_jobs(self):
        r = self.run_limited("sh", "-c", 'echo "$(nproc) $GOW_JOBS"')
        self.assertEqual(r.returncode, 0, r.stderr)
        cpus, jobs = r.stdout.split()
        self.assertLessEqual(int(cpus), 2)
        self.assertEqual(jobs, "2")

    def test_command_holds_the_lock_while_it_runs(self):
        # A second check cannot take the lock while the first is running.
        r = self.run_limited("flock", "-n", self.env["GOW_LOCK"], "true")
        self.assertNotEqual(r.returncode, 0)

    def test_lock_is_free_afterwards(self):
        self.assertEqual(self.run_limited("true").returncode, 0)
        r = subprocess.run(["flock", "-n", self.env["GOW_LOCK"], "true"])
        self.assertEqual(r.returncode, 0)

    def test_exit_status_passes_through(self):
        self.assertEqual(self.run_limited("sh", "-c", "exit 3").returncode, 3)


if __name__ == "__main__":
    unittest.main()
