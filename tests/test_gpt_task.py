"""Tests for tools/codex/gpt_task.py: the parts that keep a run on the
person's ChatGPT plan and inside its sandbox."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "codex"))
import gpt_task  # noqa: E402


class Env(unittest.TestCase):
    def test_api_keys_removed(self):
        env = gpt_task.clean_env({"OPENAI_API_KEY": "k", "openai_api_key": "k",
                                  "CODEX_API_KEY": "k", "PATH": "p"}, "/h")
        self.assertEqual(env, {"PATH": "p", "CODEX_HOME": "/h"})


class Login(unittest.TestCase):
    def test_chatgpt(self):
        self.assertTrue(gpt_task.signed_in_with_chatgpt("Logged in using ChatGPT\n", 0))

    def test_api_key_refused(self):
        self.assertFalse(gpt_task.signed_in_with_chatgpt("Logged in using an API key - sk-***", 0))

    def test_not_logged_in_refused(self):
        self.assertFalse(gpt_task.signed_in_with_chatgpt("Not logged in", 1))


class Args(unittest.TestCase):
    def test_workspace_write(self):
        a = gpt_task.codex_args("codex", "/wt", "/run", ["/extra"], False)
        self.assertEqual(a[a.index("--sandbox") + 1], "workspace-write")
        self.assertIn(os.path.join("/run", "work"), a)
        self.assertIn("/extra", a)
        self.assertEqual(a[-1], "-")

    def test_read_only_adds_no_writable_dirs(self):
        a = gpt_task.codex_args("codex", "/wt", "/run", ["/extra"], True)
        self.assertEqual(a[a.index("--sandbox") + 1], "read-only")
        self.assertNotIn("--add-dir", a)

    def test_prompt_starts_with_preamble(self):
        p = gpt_task.build_prompt("# Rules\n\n", "\nDo X.\n")
        self.assertTrue(p.startswith("# Rules"))
        self.assertTrue(p.endswith("Do X.\n"))


if __name__ == "__main__":
    unittest.main()
