"""Tests for tools/gitenv.py: git from WSL on a worktree that Windows git made."""
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gitenv  # noqa: E402

IDENTITY = {"GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@example.invalid",
            "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@example.invalid"}


class Translate(unittest.TestCase):
    def test_drive_paths(self):
        self.assertEqual(gitenv.windows_to_wsl("E:/Games/gow/repo/.git/worktrees/a"),
                         "/mnt/e/Games/gow/repo/.git/worktrees/a")
        self.assertEqual(gitenv.windows_to_wsl("C:\\x\\y"), "/mnt/c/x/y")
        self.assertEqual(gitenv.windows_to_wsl("/e/Games/gow/repo/.git/worktrees/a"),
                         "/mnt/e/Games/gow/repo/.git/worktrees/a")
        self.assertIsNone(gitenv.windows_to_wsl("/home/x/.git/worktrees/a"))
        self.assertIsNone(gitenv.windows_to_wsl("../.git/worktrees/a"))

    def test_existing_linux_path_is_not_a_drive(self):
        path = "/e/data/.git/worktrees/a"
        self.assertIsNone(gitenv.windows_to_wsl(path, exists=lambda p: p == path))
        self.assertEqual(gitenv.windows_to_wsl(path, exists=lambda p: False),
                         "/mnt/e/data/.git/worktrees/a")

    def test_location_vars_dropped(self):
        with tempfile.TemporaryDirectory() as d:
            env = gitenv.env_for(d, {"GIT_DIR": "/elsewhere", "GIT_WORK_TREE": "/x",
                                     "PATH": "p"}, native=False)
        self.assertEqual(env, {"PATH": "p"})


@unittest.skipIf(os.name == "nt", "simulates WSL reading a Windows-made worktree")
class WindowsMadeWorktree(unittest.TestCase):
    """A worktree whose .git file holds a drive path, read through a fake
    mount root in which drive z: is the real filesystem root."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = os.path.realpath(self.tmp.name)
        self.main = os.path.join(base, "repo")
        self.wt = os.path.join(base, "worktrees", "a")
        env = dict(os.environ, **IDENTITY)
        git = lambda *a, cwd: subprocess.run(["git", *a], cwd=cwd, env=gitenv.env_for(cwd, env),
                                             check=True, capture_output=True)
        os.makedirs(self.main)
        git("init", "-q", "-b", "main", cwd=self.main)
        with open(os.path.join(self.main, "f.txt"), "w") as f:
            f.write("x\n")
        git("add", "f.txt", cwd=self.main)
        git("commit", "-q", "-m", "one", cwd=self.main)
        git("worktree", "add", "-q", "--detach", self.wt, cwd=self.main)
        self.gitdir = os.path.join(self.main, ".git", "worktrees", "a")
        # Rewrite the .git file the way Git for Windows writes it: drive z:, forward slashes.
        self.write_dotgit(f"Z:{self.gitdir}")
        self.mount = os.path.join(base, "mnt")
        os.makedirs(self.mount)
        os.symlink("/", os.path.join(self.mount, "z"))

    def tearDown(self):
        self.tmp.cleanup()

    def write_dotgit(self, target):
        with open(os.path.join(self.wt, ".git"), "w") as f:
            f.write(f"gitdir: {target}\n")

    def test_plain_git_cannot_read_it(self):
        r = subprocess.run(["git", "ls-files"], cwd=self.wt, capture_output=True,
                           env=gitenv.env_for(self.wt, native=True))
        self.assertNotEqual(r.returncode, 0)

    def test_translated_env_reads_it(self):
        env = gitenv.env_for(self.wt, mount_root=self.mount, native=False)
        r = subprocess.run(["git", "ls-files"], cwd=self.wt, env=env,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(r.stdout.split(), ["f.txt"])

    def test_msys_style_path(self):
        # MSYS2 git (such as devkitPro's) writes /z/... instead of Z:/...
        self.write_dotgit(f"/z{self.gitdir}")
        env = gitenv.env_for(self.wt, mount_root=self.mount, native=False)
        r = subprocess.run(["git", "ls-files"], cwd=self.wt, env=env,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(r.stdout.split(), ["f.txt"])

    def test_main_checkout_untouched(self):
        env = gitenv.env_for(self.main, native=False)
        self.assertNotIn("GIT_DIR", env)


if __name__ == "__main__":
    unittest.main()
