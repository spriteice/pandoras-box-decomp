"""Tests for tools/setup_toolchain.py and the pins in config/toolchain.toml."""
from contextlib import redirect_stdout
import hashlib
import io
import os
from pathlib import Path
import re
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import setup_toolchain  # noqa: E402

SHA256 = re.compile(r"[0-9a-f]{64}")


class Config(unittest.TestCase):
    def test_every_archive_is_pinned(self):
        cfg = setup_toolchain.load()
        self.assertRegex(cfg["runner"]["sha256"], SHA256)
        self.assertTrue(cfg["runner"]["url"].startswith("https://"))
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


class Install(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(redirect_stdout(io.StringIO()))

    def test_game_only_overrides_root_and_cache_and_checks_files(self):
        archive = io.BytesIO()
        with tarfile.open(fileobj=archive, mode="w:gz") as tar:
            info = tarfile.TarInfo("bin/driver")
            info.size = 2
            tar.addfile(info, io.BytesIO(b"cc"))
        data = archive.getvalue()
        cfg = {
            "base_url": "https://unused.invalid",
            "archive": [{"file": "other.tar.gz"},
                        {"file": "game.tar.gz", "sha256": hashlib.sha256(data).hexdigest()}],
            "game_compiler": {"name": "game", "files": [
                {"path": "bin/driver", "sha256": hashlib.sha256(b"cc").hexdigest()}]},
        }
        args = ["--game-only", "--compiler-dir", str(self.root)]
        with patch.object(setup_toolchain, "load", return_value=cfg), \
                patch("urllib.request.urlopen", return_value=io.BytesIO(data)) as fetch:
            self.assertEqual(setup_toolchain.main(args), 0)
            fetch.assert_called_once_with(cfg["base_url"] + "/game.tar.gz")
            self.assertEqual((self.root / "game/bin/driver").read_bytes(), b"cc")
            self.assertFalse((self.root / "other").exists())
            cfg["game_compiler"]["files"][0]["sha256"] = "wrong"
            self.assertEqual(setup_toolchain.main(args), 1)
            (self.root / "_dl/game.tar.gz").write_bytes(b"bad")
            with self.assertRaisesRegex(SystemExit, "SHA-256"):
                setup_toolchain.main(args)

    def test_full_install_still_includes_bundle(self):
        cfg = {"compiler_dir": str(self.root), "archive": [{"file": "single.tar.gz"}],
               "bundle": {"file": "bundle.tar.gz", "install": ["inside"]}}
        with patch.object(setup_toolchain, "fetch", side_effect=["one", "many"]), \
                patch.object(setup_toolchain, "unpack") as unpack:
            setup_toolchain.install(cfg)
        self.assertEqual(unpack.call_count, 2)
        unpack.assert_any_call("one", str(self.root / "single"))
        unpack.assert_any_call("many", str(self.root / "inside"), members_under="inside")

    def test_runner_installs_executable_and_refuses_wrong_hash(self):
        url = "https://unused.invalid/run"
        cfg = {"runner": {"url": url, "sha256": hashlib.sha256(b"tool").hexdigest()}}
        args = ["--runner", str(self.root)]
        with patch.object(setup_toolchain, "load", return_value=cfg), \
                patch("urllib.request.urlopen", return_value=io.BytesIO(b"tool")) as fetch:
            self.assertEqual(setup_toolchain.main(args), 0)
            fetch.assert_called_once_with(url)
            path = self.root / "run"
            self.assertTrue(os.access(path, os.X_OK))
            path.write_bytes(b"tampered")
            with self.assertRaisesRegex(SystemExit, "SHA-256"):
                setup_toolchain.main(args)
            self.assertFalse(path.exists())


if __name__ == "__main__":
    unittest.main()
