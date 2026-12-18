"""Tests for tools/codex/gpt_task.py: the parts that keep a run on the
person's ChatGPT plan and inside its sandbox."""
import os
import subprocess
import sys
import tempfile
import tomllib
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "codex"))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gitenv  # noqa: E402
import gpt_task  # noqa: E402

DENY = ["/mnt/x/disc", "/mnt/x/other project"]


def profile():
    with open(gpt_task.DEFAULT_PROFILE, encoding="utf-8") as f:
        return f.read()


class Env(unittest.TestCase):
    def test_git_pointed_at_a_windows_made_worktree(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, ".git"), "w") as f:
                f.write("gitdir: E:/Games/x/repo/.git/worktrees/wt\n")
            env = gpt_task.clean_env({"PATH": "p", "GIT_INDEX_FILE": "/elsewhere"},
                                     "/h", "/t", d)
            if os.name != "nt":
                self.assertEqual(env["GIT_DIR"], "/mnt/e/Games/x/repo/.git/worktrees/wt")
                self.assertEqual(env["GIT_WORK_TREE"], os.path.abspath(d))
            self.assertNotIn("GIT_INDEX_FILE", env)

    def test_processor_settings_not_passed_on(self):
        # The run is started with GOW_CPUS=0-3; a byte match inside it must
        # fall back to limit.sh's two processors.
        env = gpt_task.clean_env({"GOW_CPUS": "0-3", "GOW_JOBS": "4", "PATH": "p"}, "/h", "/t")
        self.assertNotIn("GOW_CPUS", env)
        self.assertNotIn("GOW_JOBS", env)

    def test_api_keys_removed(self):
        env = gpt_task.clean_env({"OPENAI_API_KEY": "k", "openai_api_key": "k",
                                  "CODEX_API_KEY": "k", "CODEX_ACCESS_TOKEN": "k",
                                  "PATH": "p"}, "/h", "/run/work/tmp")
        self.assertEqual(env, {"PATH": "p", "CODEX_HOME": "/h", "TMPDIR": "/run/work/tmp",
                               "TMP": "/run/work/tmp", "TEMP": "/run/work/tmp"})


class Login(unittest.TestCase):
    def test_chatgpt(self):
        self.assertTrue(gpt_task.signed_in_with_chatgpt("Logged in using ChatGPT\n", 0))

    def test_api_key_refused(self):
        self.assertFalse(gpt_task.signed_in_with_chatgpt("Logged in using an API key - sk-***", 0))

    def test_not_logged_in_refused(self):
        self.assertFalse(gpt_task.signed_in_with_chatgpt("Not logged in", 1))


class Profile(unittest.TestCase):
    def test_no_sandbox_mode(self):
        # sandbox_mode (or --sandbox) makes Codex ignore the permissions
        # profile and with it every deny rule.
        cfg = tomllib.loads(profile())
        self.assertNotIn("sandbox_mode", cfg)
        self.assertNotIn("sandbox_workspace_write", cfg)
        self.assertEqual(cfg["default_permissions"], gpt_task.WRITER)

    def test_plan_and_model(self):
        cfg = tomllib.loads(profile())
        self.assertEqual(cfg["forced_login_method"], "chatgpt")
        self.assertEqual(cfg["model"], "gpt-6.3-astra")
        self.assertEqual(cfg["model_reasoning_effort"], "high")
        self.assertEqual(cfg["approval_policy"], "never")

    def test_no_network(self):
        cfg = tomllib.loads(profile())
        for name in (gpt_task.WRITER, gpt_task.READER):
            self.assertIs(cfg["permissions"][name]["network"]["enabled"], False, name)
        self.assertEqual(cfg["permissions"][gpt_task.READER]["extends"], ":read-only")


class Config(unittest.TestCase):
    def build(self, worktree="/mnt/x/gow/worktrees/a"):
        return tomllib.loads(gpt_task.build_config(profile(), DENY, worktree, "/mnt/x/run/work"))

    def test_deny_rules_in_both_profiles(self):
        cfg = self.build()
        for name in (gpt_task.WRITER, gpt_task.READER):
            fs = cfg["permissions"][name]["filesystem"]
            for path in DENY:
                self.assertEqual(fs[path], "deny", (name, path))
            self.assertEqual(fs[":slash_tmp"], "deny", name)

    def test_only_the_writer_writes_the_work_folder(self):
        cfg = self.build()
        self.assertEqual(cfg["permissions"][gpt_task.WRITER]["filesystem"]["/mnt/x/run/work"], "write")
        self.assertNotIn("/mnt/x/run/work", cfg["permissions"][gpt_task.READER]["filesystem"])

    def test_worktree_inside_denied_folder_refused(self):
        with self.assertRaises(gpt_task.Refused):
            gpt_task.build_config(profile(), DENY, "/mnt/x/disc/wt", "/r/work")

    def test_quotes_in_paths_survive(self):
        cfg = tomllib.loads(gpt_task.build_config(profile(), ['/mnt/x/a "b"'], "/w", "/r/work"))
        self.assertEqual(cfg["permissions"][gpt_task.WRITER]["filesystem"]['/mnt/x/a "b"'], "deny")


class DenyFile(unittest.TestCase):
    def read(self, text):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, gpt_task.DENY_FILE)
            if text is not None:
                with open(path, "w", encoding="utf-8") as f:
                    f.write(text)
            return gpt_task.read_deny(path)

    def test_reads_paths(self):
        self.assertEqual(self.read("# comment\n/a/b\n\n/c/\n"), ["/a/b", "/c"])

    def test_missing_refused(self):
        with self.assertRaises(gpt_task.Refused):
            self.read(None)

    def test_empty_refused(self):
        with self.assertRaises(gpt_task.Refused):
            self.read("# nothing\n")

    def test_relative_refused(self):
        with self.assertRaises(gpt_task.Refused):
            self.read("disc\n")


class Args(unittest.TestCase):
    def test_never_passes_sandbox(self):
        for read_only in (False, True):
            a = gpt_task.codex_args("codex", "/wt", "/run", read_only)
            self.assertNotIn("--sandbox", a)
            self.assertNotIn("-s", a)
            self.assertEqual(a[-1], "-")

    def test_read_only_selects_reader(self):
        a = gpt_task.codex_args("codex", "/wt", "/run", True)
        self.assertEqual(a[a.index("-c") + 1], f'default_permissions="{gpt_task.READER}"')
        self.assertNotIn("-c", gpt_task.codex_args("codex", "/wt", "/run", False))

    def test_prompt_starts_with_preamble(self):
        p = gpt_task.build_prompt("# Rules\n\n", "\nDo X.\n")
        self.assertTrue(p.startswith("# Rules"))
        self.assertTrue(p.endswith("Do X.\n"))


def git(*args, cwd):
    # Inherited GIT_DIR and the like are dropped, so a throwaway repository
    # can never write into the real one.
    env = {k: v for k, v in os.environ.items() if k not in gitenv.GIT_LOCATION_VARS}
    subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True,
                   env=dict(env, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t",
                            GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t"))


class Worktree(unittest.TestCase):
    def test_main_checkout_refused_linked_worktree_accepted(self):
        with tempfile.TemporaryDirectory() as d:
            main = os.path.join(d, "repo")
            os.makedirs(main)
            git("init", "-q", cwd=main)
            git("commit", "-q", "--allow-empty", "-m", "x", cwd=main)
            git("worktree", "add", "-q", "-b", "w", os.path.join(d, "wt"), cwd=main)
            with self.assertRaises(gpt_task.Refused):
                gpt_task.check_worktree(main)
            gpt_task.check_worktree(os.path.join(d, "wt"))


class Prepare(unittest.TestCase):
    def test_refused_outside_limit_sh(self):
        with tempfile.TemporaryDirectory() as d:
            main = os.path.join(d, "repo")
            os.makedirs(main)
            git("init", "-q", cwd=main)
            git("commit", "-q", "--allow-empty", "-m", "x", cwd=main)
            git("worktree", "add", "-q", "-b", "w", os.path.join(d, "wt"), cwd=main)
            args = gpt_task.argparse.Namespace(
                cd=os.path.join(d, "wt"), out=os.path.join(d, "run"), task="x",
                read_only=False, profile=gpt_task.DEFAULT_PROFILE, codex="codex")
            old = os.environ.pop("GOW_LOCK_HELD", None)
            try:
                with self.assertRaises(gpt_task.Refused):
                    gpt_task.prepare(args)
            finally:
                if old is not None:
                    os.environ["GOW_LOCK_HELD"] = old
            self.assertFalse(os.path.exists(os.path.join(d, "run")))


if __name__ == "__main__":
    unittest.main()
