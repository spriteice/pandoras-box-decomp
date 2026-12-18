"""Tests for tools/iso9660.py, tools/hash_disc.py and tools/extract_disc.py
against a small ISO9660 image built here."""
import contextlib
import hashlib
import io
import os
import struct
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import extract_disc  # noqa: E402
import hash_disc  # noqa: E402
import iso9660  # noqa: E402

S = iso9660.SECTOR


def record(name, lba, size, flags=0):
    n = name.encode()
    length = 33 + len(n) + (len(n) + 1) % 2
    r = bytearray(length)
    r[0] = length
    struct.pack_into("<I", r, 2, lba)
    struct.pack_into(">I", r, 6, lba)
    struct.pack_into("<I", r, 10, size)
    struct.pack_into(">I", r, 14, size)
    r[25] = flags
    r[32] = len(n)
    r[33:33 + len(n)] = n
    return bytes(r)


def build_image(files, subdir_files=()):
    """files: [(name, [chunk, ...])]; several chunks make a multi-extent file."""
    sectors = {}
    next_lba = 20

    def place(data):
        nonlocal next_lba
        lba = next_lba
        sectors[lba] = data
        next_lba += max(1, -(-len(data) // S))
        return lba

    def directory(entries, self_lba_holder):
        body = record("\0", 0, S, 2) + record("\1", 0, S, 2)
        for name, chunks in entries:
            for i, chunk in enumerate(chunks):
                flags = iso9660.FLAG_MULTI_EXTENT if i < len(chunks) - 1 else 0
                body += record(name + ";1", place(chunk), len(chunk), flags)
        return body

    sub = directory(subdir_files, None)
    sub_lba = place(sub.ljust(S, b"\0"))
    root = directory(files, None) + record("DATA", sub_lba, S, iso9660.FLAG_DIRECTORY)
    root_lba = place(root.ljust(S, b"\0"))

    pvd = bytearray(S)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[iso9660.ROOT_RECORD:iso9660.ROOT_RECORD + 34] = record("\0", root_lba, S, 2)
    img = bytearray(next_lba * S)
    img[16 * S:17 * S] = pvd
    for lba, data in sectors.items():
        img[lba * S:lba * S + len(data)] = data
    return bytes(img)


CNF = b"BOOT2 = cdrom0:\\SLUS_000.01;1\r\nVER = 1.00\r\n"
EXE = b"\x7fELF" + b"x" * 5000
IMAGE_FILES = [("SYSTEM.CNF", [CNF]), ("SLUS_000.01", [EXE]), ("BIG.PAK", [b"a" * S, b"b" * 100])]


class Iso(unittest.TestCase):
    def test_walk_and_multi_extent(self):
        img = build_image(IMAGE_FILES, [("X.BIN", [b"y" * 10])])
        f = io.BytesIO(img)
        files = dict(iso9660.list_files(f))
        self.assertEqual(sorted(files), ["BIG.PAK", "DATA/X.BIN", "SLUS_000.01", "SYSTEM.CNF"])
        self.assertEqual(iso9660.read_file(f, files["BIG.PAK"]), b"a" * S + b"b" * 100)
        self.assertEqual(iso9660.read_file(f, files["DATA/X.BIN"]), b"y" * 10)

    def test_not_iso(self):
        with self.assertRaises(iso9660.IsoError):
            iso9660.list_files(io.BytesIO(bytes(20 * S)))


class Hash(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.iso = os.path.join(self.tmp.name, "game.iso")
        with open(self.iso, "wb") as f:
            f.write(build_image(IMAGE_FILES))

    def tearDown(self):
        self.tmp.cleanup()

    def test_write_then_check(self):
        cfg = os.path.join(self.tmp.name, "disc.toml")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(hash_disc.main([self.iso, "--write", cfg]), 0)
        entries = hash_disc.load(cfg)
        big = next(e for e in entries if e["path"] == "BIG.PAK")
        self.assertEqual(big["sha1"], hashlib.sha1(b"a" * S + b"b" * 100).hexdigest())
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(hash_disc.main([self.iso, "--check", cfg]), 0)

    def test_check_finds_difference(self):
        good = hash_disc.hash_image(self.iso)
        bad = [dict(e, sha1="0" * 40) if e["path"] == "SYSTEM.CNF" else e for e in good]
        self.assertEqual(hash_disc.compare(bad, good), ["differs: SYSTEM.CNF"])
        self.assertEqual(hash_disc.compare(good[1:], good), [f"not in config: {good[0]['path']}"])


class Extract(unittest.TestCase):
    def test_boot_name(self):
        self.assertEqual(extract_disc.boot_name(CNF.decode()), "SLUS_000.01")

    def test_verify(self):
        expected = {"SLUS_000.01": {"size": len(EXE), "sha1": hashlib.sha1(EXE).hexdigest()}}
        self.assertIsNone(extract_disc.verify("SLUS_000.01", EXE, expected))
        self.assertIsNotNone(extract_disc.verify("SLUS_000.01", EXE + b"!", expected))
        self.assertIsNotNone(extract_disc.verify("OTHER", EXE, expected))

    def test_config_names_this_game(self):
        self.assertIn("SCUS_973.99", extract_disc.load_expected())


if __name__ == "__main__":
    unittest.main()
