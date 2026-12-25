import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

from tests.elf_writer import object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import elf32
import hash_functions as hf


def instruction(address):
    return f"  /* {address:x} {address:08x} {0:08x} */\n"


class Manifest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.base = hf.SHARD - 8
        self.code = words(1, 0, 2, 0, 3)
        self.text = elf32.Elf(object_file(self.code, address=self.base, executable=True)).section(".text")
        self.asm = self.folder / "nested/test.s"
        self.asm.parent.mkdir()
        self.asm.write_text("glabel first\n" + instruction(self.base) + instruction(self.base + 4)
                            + "glabel last\n" + instruction(self.base + 16) + instruction(self.base + 20))
        self.config = self.folder / "symbols.txt"
        self.config.write_text(f"first = {self.base:#x}; // type:func\n"
                               f"middle = {self.base+8:#x}; // type:func size:0x8\n"
                               "ignored = 0x0; // type:data\n")

    def test_split_config_padding_and_stable_shards(self):
        symbols = hf.definitions(self.config)
        records = hf.generate(self.text, self.folder, symbols)
        self.assertEqual([r.size for r in records], [8, 8, 4])
        self.assertEqual(records[0].sha256, hashlib.sha256(self.code[:8]).hexdigest())
        files = hf.render(records)
        self.assertEqual(len(files), 2)
        symbols["renamed"] = symbols.pop("middle")
        self.assertEqual(files, hf.render(hf.generate(self.text, self.folder, symbols)))
        hf.sync(self.folder, files, True)
        self.assertEqual(list(hf.load_manifest(self.folder).values()), records)
        self.assertFalse(hf.sync(self.folder, files, False))
        (self.folder / next(iter(files))).write_text("changed")
        (self.folder / "stale.toml").write_text("extra")
        self.assertEqual(len(hf.sync(self.folder, files, False)), 2)
        hf.sync(self.folder, files, True)
        self.assertFalse(hf.sync(self.folder, files, False))

    def test_matchings_copies_are_ignored(self):
        # splat's copy of a decompiled function neither covers the split nor
        # adds a start: only the configured size does.
        copy = self.folder / hf.MATCHINGS / "unit" / "middle.s"
        copy.parent.mkdir(parents=True)
        copy.write_text("glabel middle\n" + instruction(self.base + 8) + instruction(self.base + 12)
                        + "glabel bogus\n" + instruction(self.base + 12))
        records = hf.generate(self.text, self.folder, hf.definitions(self.config))
        self.assertEqual([r.size for r in records], [8, 8, 4])
        self.assertNotIn("bogus", {label for _, label, _ in hf.assembly(self.folder)})

    def test_split_gap_overlap_and_missing_instruction(self):
        for size, message in [(4, "gap"), (12, "overlap")]:
            with self.assertRaisesRegex(ValueError, message):
                hf.generate(self.text, self.folder, {"middle": hf.Definition(self.base + 8, True, size)})
        self.asm.write_text("glabel stray\n")
        with self.assertRaisesRegex(ValueError, "missing instruction"):
            hf.generate(self.text, self.folder, {})

    def test_manifest_must_tile_whole_text(self):
        for spans in ([(4, 12)], [(0, 8)], [(0, 8), (4, 12)], [(0, 4), (8, 8)], [(0, 20)]):
            with self.subTest(spans=spans), self.assertRaises(ValueError):
                hf.validate([hf.Record(start, size, "0"*64) for start, size in spans], 0, 16)

    def test_linker_script_comments(self):
        self.config.write_text("/* two\n   lines = 0x1; */\nzero = 0x0; /* a size */\nbad line\n")
        with self.assertRaisesRegex(ValueError, ":4: invalid"):
            hf.definitions(self.config)
        self.config.write_text(self.config.read_text().replace("bad line\n", ""))
        self.assertEqual(hf.definitions(self.config), {"zero": hf.Definition(0, False)})

    def test_duplicate_symbols_fail(self):
        self.config.write_text(self.config.read_text() * 2)
        with self.assertRaisesRegex(ValueError, "duplicate"):
            hf.definitions(self.config)
