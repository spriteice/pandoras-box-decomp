"""Tests for tools/limit.sh: the processor cap and one check at a time."""
import fcntl
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIMIT = os.path.join(ROOT, "tools", "limit.sh")
HAVE_TOOLS = all(shutil.which(t) for t in ("sh", "flock", "taskset", "nproc", "timeout"))


@unittest.skipUnless(HAVE_TOOLS, "needs sh, flock, taskset, nproc and timeout (Linux)")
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

    def test_background_child_does_not_keep_the_lock(self):
        # A compile leaves Wine's session running. Give the background
        # child a pipe that stays open until after the second lock attempt.
        # Save stdin before the shell redirects a background job to /dev/null.
        read, write = os.pipe()
        try:
            r = subprocess.run(["timeout", "20", "sh", LIMIT, "sh", "-c", "exec 9<&0; cat <&9 &"],
                               stdin=read, env=self.env)
            self.assertEqual(r.returncode, 0, "the command waited for its background child")
            r = subprocess.run(["flock", "-n", self.env["GOW_LOCK"], "true"])
            self.assertEqual(r.returncode, 0, "the command's background child still holds the lock")
        finally:
            os.close(read)
            os.close(write)

    def test_waiting_is_announced(self):
        with open(self.env["GOW_LOCK"], "w") as held:
            fcntl.flock(held, fcntl.LOCK_EX)
            waiter = subprocess.Popen(["sh", LIMIT, "true"], env=self.env,
                                      stderr=subprocess.PIPE, text=True)
            first = waiter.stderr.readline()
            fcntl.flock(held, fcntl.LOCK_UN)
        self.assertEqual(waiter.wait(timeout=20), 0)
        waiter.stderr.close()
        self.assertIn("waiting for it to finish", first)

    def test_nested_call_shares_the_lock(self):
        # A subagent run holds the lock; the checks it runs through limit.sh
        # must not wait for it (they would wait forever).
        # The inner call runs in a child process, as a subagent's commands do,
        # so the outer process still holds the lock while it runs.
        r = subprocess.run(["timeout", "20", "sh", LIMIT, "sh", "-c", 'sh "$0" true; true', LIMIT],
                           env=self.env, capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertNotIn("waiting", r.stderr)

    def test_nested_call_cannot_widen_processors(self):
        r = self.run_limited("sh", LIMIT, "sh", "-c", "nproc")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertLessEqual(int(r.stdout), 2)

    def test_other_lock_still_waits(self):
        # Holding one lock says nothing about another: a call with a
        # different GOW_LOCK takes its own.
        other = os.path.join(self.tmp.name, "other")
        r = self.run_limited("sh", "-c", 'GOW_LOCK="$0" sh "$1" flock -n "$0" true',
                             other, LIMIT)
        self.assertNotEqual(r.returncode, 0)

    def test_exit_status_passes_through(self):
        self.assertEqual(self.run_limited("sh", "-c", "exit 3").returncode, 3)


if __name__ == "__main__":
    unittest.main()
