"""Tests for tools/setup_toolchain.py and the pins in config/toolchain.toml."""
import hashlib
import io
import os
import re
import sys
import tarfile
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import setup_toolchain  # noqa: E402

SHA256 = re.compile(r"[0-9a-f]{64}")


class Config(unittest.TestCase):
    def test_every_archive_is_pinned(self):
        cfg = setup_toolchain.load()
        for e in cfg["archive"] + [cfg["bundle"]]:
            self.assertRegex(e["sha256"], SHA256, e["file"])
        for f in cfg["game_compiler"]["files"]:
            self.assertRegex(f["sha256"], SHA256, f["path"])

    def test_game_compiler_comes_from_an_archive(self):
        cfg = setup_toolchain.load()
        names = {e["file"].split(".tar.")[0] for e in cfg["archive"]}
        self.assertIn(cfg["game_compiler"]["name"], names)


class Versions(unittest.TestCase):
    def test_prefix(self):
        self.assertTrue(setup_toolchain.version_matches("2.42-4ubuntu2.5", "2.42"))
        self.assertTrue(setup_toolchain.version_matches("1:9.0~repack-4build3", "9.0"))
        self.assertFalse(setup_toolchain.version_matches("2.421-1", "2.42"))
        self.assertTrue(setup_toolchain.version_matches("4.3-4.1build2", None))


class Fetch(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.cfg = {"cache_dir": self.tmp.name, "base_url": "http://unused.invalid"}

    def tearDown(self):
        self.tmp.cleanup()

    def cached(self, data):
        path = os.path.join(self.tmp.name, "c.tar.gz")
        with open(path, "wb") as f:
            f.write(data)
        return path

    def test_good_hash_is_kept(self):
        path = self.cached(b"abc")
        entry = {"file": "c.tar.gz", "sha256": hashlib.sha256(b"abc").hexdigest()}
        self.assertEqual(setup_toolchain.fetch(self.cfg, entry), path)

    def test_bad_hash_is_refused_and_removed(self):
        path = self.cached(b"tampered")
        entry = {"file": "c.tar.gz", "sha256": hashlib.sha256(b"abc").hexdigest()}
        with self.assertRaises(SystemExit):
            setup_toolchain.fetch(self.cfg, entry)
        self.assertFalse(os.path.exists(path))

    def test_unpack_one_folder_of_a_bundle(self):
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode="w:gz") as t:
            for name in ("keep/bin/cc.exe", "skip/bin/cc.exe"):
                info = tarfile.TarInfo(name)
                info.size = 2
                t.addfile(info, io.BytesIO(b"hi"))
        archive = self.cached(buf.getvalue())
        dest = os.path.join(self.tmp.name, "out", "keep")
        os.makedirs(os.path.dirname(dest))
        setup_toolchain.unpack(archive, dest, members_under="keep")
        self.assertTrue(os.path.exists(os.path.join(dest, "bin", "cc.exe")))
        self.assertFalse(os.path.exists(os.path.join(self.tmp.name, "out", "skip")))


if __name__ == "__main__":
    unittest.main()
