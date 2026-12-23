"""Tests for tools/proc.py: output through files, not pipes."""
import os
import sys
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

    def test_returns_while_a_child_still_holds_the_output(self):
        # Like wineserver after a compile, the child keeps stdout and
        # stderr open. Save stdin on fd 9 before starting the background
        # job so it blocks until the test closes the write end.
        read, write = os.pipe()
        done = threading.Event()
        box = {}

        def target():
            box["r"] = proc.run(["sh", "-c", "exec 9<&0; cat <&9 & echo ok"], stdin=read)
            done.set()

        thread = threading.Thread(target=target, daemon=True)
        thread.start()
        try:
            self.assertTrue(done.wait(30), "run waited for the command's background child")
        finally:
            os.close(write)
            thread.join()
            os.close(read)
        self.assertEqual(box["r"].stdout, "ok\n")


if __name__ == "__main__":
    unittest.main()
