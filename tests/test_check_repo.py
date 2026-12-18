"""Tests for tools/check_repo.py. Each rule has a case that it must refuse."""
import hashlib
import os
import sys
import tempfile
import tomllib
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_repo  # noqa: E402
import gitenv  # noqa: E402

# Built at run time so this file never holds a session link itself.
SESSION_LINK = "https://claude.ai/code/" + "session_" + "01AbCdEfGhIjKlMnOpQrSt"


def guard():
    with open(os.path.join(ROOT, check_repo.GUARD), "rb") as f:
        return tomllib.load(f)


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def rules(banned=None):
    return check_repo.Rules(guard(), banned or {})


class FileRules(unittest.TestCase):
    def setUp(self):
        self.r = rules({hashlib.sha1(b"disc bytes").hexdigest(): "SYSTEM.CNF"})

    def refused(self, path, data):
        return self.r.check_file(path, data)

    def test_plain_source_passes(self):
        self.assertEqual(self.refused("src/vid.cpp", b"void f() {}\n"), [])

    def test_docs_named_like_dirs_pass(self):
        self.assertEqual(self.refused("docs/build.md", b"# Build\n"), [])

    def test_session_link(self):
        self.assertTrue(self.refused("docs/x.md", SESSION_LINK.encode()))

    def test_project_thread_link_passes(self):
        link = b"https://claude.ai/code/project/chan_01ABC?thread=cmsg_01DEF"
        self.assertEqual(self.refused("docs/x.md", link), [])

    def test_disc_hash(self):
        self.assertTrue(self.refused("src/renamed.txt", b"disc bytes"))

    def test_forbidden_dir(self):
        self.assertTrue(self.refused("asm/text_00100000.s", b"nop\n"))
        self.assertTrue(self.refused("disc/SYSTEM.CNF", b"BOOT2\n"))

    def test_forbidden_extension(self):
        self.assertTrue(self.refused("data/thing.ISO", b"x"))
        self.assertTrue(self.refused("lib/libkernl.a", b"x"))

    def test_forbidden_name(self):
        self.assertTrue(self.refused("include/eekernel.h", b"int x;\n"))

    def test_readme_anywhere(self):
        for path in ("README.md", "README", "docs/README.md", "src/readme.txt", "Readme.rst"):
            self.assertTrue(self.refused(path, b""), path)
        self.assertEqual(self.refused("docs/index.md", b"# Docs\n"), [])

    def test_size(self):
        self.assertTrue(self.refused("src/big.cpp", b"a" * (self.r.max_bytes + 1)))

    def test_binary(self):
        self.assertTrue(self.refused("src/x.cpp", b"int\0x"))
        self.assertTrue(self.refused("src/x.cpp", b"\xff\xfe"))

    def test_copyright_text(self):
        text = b"/* Copy" + b"right (C) 2002 Sony Computer Entertainment Inc. */\n"
        self.assertTrue(self.refused("include/x.h", text))

    def test_listing(self):
        line = b"/* 1000 " + b"00100000 27BDFFF0 */  addiu $sp, $sp, -0x10\n"
        self.assertTrue(self.refused("src/x.s", line))

    def test_data_directives(self):
        many = b".word 0x0\n" * self.r.directive_limit
        self.assertTrue(self.refused("src/x.s", many))
        self.assertEqual(self.refused("src/x.s", b".word 0x0\n" * (self.r.directive_limit - 1)), [])
        commented = b"/* 2B1300 */ .word 0x0\n" * self.r.directive_limit
        self.assertTrue(self.refused("src/x.s", commented))

    def test_allow_entry(self):
        g = guard()
        g["allow"] = [{"path": "docs/*.png", "rule": "forbidden_extensions", "why": "test"}]
        r = check_repo.Rules(g, {})
        self.assertEqual(r.check_file("docs/diagram.png", b"text"), [])
        self.assertTrue(r.check_file("src/diagram.png", b"text"))


class Text(unittest.TestCase):
    def test_pr_body(self):
        self.assertTrue(rules().check_text("pr", "footer " + SESSION_LINK))
        self.assertEqual(rules().check_text("pr", "no links"), [])


class Commits(unittest.TestCase):
    """Run against a throwaway repository with the real guard config."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = self.tmp.name
        self.git("init", "-q", "-b", "main")
        with open(os.path.join(ROOT, check_repo.GUARD), "rb") as f:
            write(os.path.join(self.dir, check_repo.GUARD), f.read())
        self.commit("config/guard.toml", None, "guard")
        self.base = self.head()

    def tearDown(self):
        self.tmp.cleanup()

    def git(self, *args):
        env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.invalid",
                   GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.invalid")
        return gitenv.run(args, self.dir, env=env, check=True,
                          capture_output=True).stdout.decode()

    def head(self):
        return self.git("rev-parse", "HEAD").strip()

    def commit(self, path, data, message):
        if data is not None:
            write(os.path.join(self.dir, path), data)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)

    def check(self):
        r = check_repo.Rules.load(self.dir)
        return check_repo.check_commits(r, [f"{self.base}..HEAD"], root=self.dir)[0]

    def test_clean_commit(self):
        self.commit("src/a.cpp", b"int a;\n", "add a")
        self.assertEqual(self.check(), [])

    def test_message_link(self):
        self.commit("src/a.cpp", b"int a;\n", "add a\n\n" + SESSION_LINK)
        self.assertTrue(self.check())

    def test_file_removed_later_is_still_refused(self):
        self.commit("disc/SCUS_973.99", b"\x7fELF", "oops")
        os.remove(os.path.join(self.dir, "disc/SCUS_973.99"))
        self.commit("x", None, "remove")
        self.assertTrue(self.check())

    def test_disc_hash_from_config(self):
        cfg = f'[[file]]\npath = "SYSTEM.CNF"\nsize = 3\nsha1 = "{hashlib.sha1(b"abc").hexdigest()}"\n'
        self.commit("config/disc_files.toml", cfg.encode(), "hashes")
        self.commit("src/renamed.txt", b"abc", "sneak")
        self.assertTrue(self.check())

    def test_tree(self):
        self.commit("src/eekernel.h", b"int x;\n", "copy sdk header")
        r = check_repo.Rules.load(self.dir)
        self.assertTrue(check_repo.check_tree(r, root=self.dir))


class PrePush(unittest.TestCase):
    def test_new_branch_checks_commits_not_on_any_remote(self):
        sha = "a" * 40
        lines = [f"refs/heads/x {sha} refs/heads/x {check_repo.ZERO_SHA}"]
        self.assertEqual(check_repo.pre_push_revs(lines), [[sha, "--not", "--remotes"]])

    def test_update_checks_new_commits(self):
        old, new = "b" * 40, "c" * 40
        lines = [f"refs/heads/x {new} refs/heads/x {old}"]
        self.assertEqual(check_repo.pre_push_revs(lines), [[f"{old}..{new}"]])

    def test_delete_pushes_nothing(self):
        lines = [f"(delete) {check_repo.ZERO_SHA} refs/heads/x {'d' * 40}"]
        self.assertEqual(check_repo.pre_push_revs(lines), [])


if __name__ == "__main__":
    unittest.main()
