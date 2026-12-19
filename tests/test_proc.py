"""Tests for tools/proc.py: output through files, not pipes."""
import os
import shlex
import sys
import tempfile
import threading
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import proc  # noqa: E402


class Run(unittest.TestCase):
    def test_output_as_text(self):
        r = proc.run(["sh", "-c", "printf 'a\\r\\nb\\n'; printf 'e\\n' >&2; exit 3"])
        self.assertEqual((r.returncode, r.stdout, r.stderr), (3, "a\nb\n", "e\n"))
        r = proc.run(["sh", "-c", "echo out; echo err >&2"], merge=True)
        self.assertEqual((r.stdout, r.stderr), ("out\nerr\n", None))

    @unittest.skipUnless(hasattr(os, "mkfifo"), "needs a FIFO")
    def test_returns_while_a_child_still_holds_the_output(self):
        # Like wineserver after a compile: a background child keeps the
        # command's stdout and stderr open. It waits on a FIFO the test
        # releases, so the test decides when it ends.
        with tempfile.TemporaryDirectory() as tmp:
            fifo = os.path.join(tmp, "release")
            os.mkfifo(fifo)
            done = threading.Event()
            box = {}

            def target():
                box["r"] = proc.run(["sh", "-c", f"cat {shlex.quote(fifo)} & echo ok"])
                done.set()

            thread = threading.Thread(target=target, daemon=True)
            thread.start()
            try:
                self.assertTrue(done.wait(30), "run waited for the command's background child")
            finally:
                with open(fifo, "w"):
                    pass
                thread.join()
            self.assertEqual(box["r"].stdout, "ok\n")


if __name__ == "__main__":
    unittest.main()
