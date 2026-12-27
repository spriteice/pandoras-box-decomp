from contextlib import redirect_stdout
import io
from pathlib import Path
import hashlib
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import hash_functions as hf
import unit_layout as layout

CONFIG = """segments:
  - [0x0, databin, header]
  - name: main
    type: code
    start: 0x10
    vram: 0x40
    bss_size: 0x20
    subsegments:
      # There is padding after text and rodata.
      - [0x10, asm, start]
      - [0x18, cpp, lib/sample] # function
      - [0x30, data, globals]
      - [0x38, .data, lib/sample]
      - [0x40, .rodata, lib/sample]
      - [0x50, rodata, constants]
      - { type: bss, vram: 0x90, name: storage }
  - [0x60, databin, trailer]
"""


class Layout(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.path = self.root / layout.CONFIG
        self.path.parent.mkdir()
        self.path.write_text(CONFIG)
        self.source = self.root / "src/lib/sample.cpp"
        self.source.parent.mkdir(parents=True)
        self.source.touch()
        self.sections = {}
        for key, offset, size in zip(layout.SECTIONS, (16, 48, 64, 96), (24, 16, 24, 32)):
            self.sections[key] = SimpleNamespace(offset=offset, address=offset+48, size=size,
                                                 data=bytes(range(offset, offset+size)))
        self.elf = SimpleNamespace(section=self.sections.__getitem__)
        self.functions = {64: hf.Record(64, 24, "0"*64)}

    def read(self):
        return layout.read(self.root, elf=self.elf)

    def test_all_forms_and_section_limits(self):
        parsed = self.read()
        self.assertEqual([(s.offset, s.address, s.end) for s in parsed.segments],
                         [(16, 64, 72), (24, 72, 88), (48, 96, 104), (56, 104, 112),
                          (64, 112, 128), (80, 128, 136), (96, 144, 176)])
        self.assertEqual(parsed.units, {"lib/sample": {".data": parsed.data[1],
                                                       ".rodata": parsed.data[2]}})

    def test_whole_bss_first_or_last_and_missing_owner(self):
        first = "{ type: bss, vram: 0x90, name: storage }"
        owned = "{ type: .bss, vram: 0x90, name: lib/sample }"
        for a, b, begin, end in [(first, owned, 145, 176), (owned, first, 144, 145)]:
            self.path.write_text(CONFIG.replace(first, a + "\n      - " + b.replace("0x90", "0x91")))
            parsed = self.read()
            segment = parsed.units["lib/sample"][".bss"]
            self.assertEqual((segment.address, segment.end), (begin, end))
            self.assertEqual(parsed.data[-1].end, 176)
        for row, error in [(owned.replace("lib/sample", "other"), "no cpp unit"),
                           (owned + "\n      - " + owned, "duplicate"),
                           (first + "\n      - " + owned, "invalid .bss range"),
                           ("[0x60, .bss, lib/sample]", "unsupported")]:
            self.path.write_text(CONFIG.replace(first, row))
            with self.subTest(row), self.assertRaisesRegex(ValueError, error):
                self.read()

    def test_bss_zero_records_are_never_written_or_counted(self):
        self.path.write_text(CONFIG.replace("name: storage }", "name: storage }\n"
                             "      - { type: .bss, vram: 0x91, name: lib/sample }"))
        files = hf.data_files(self.elf, self.read())
        self.assertNotIn(b"bss", b"".join(files.values()))
        hf.sync(self.root / "config/data", files, True)
        _, records = hf.load_layout(self.functions, root=self.root)
        for address, size in [(144, 1), (145, 31)]:
            self.assertEqual(records[address], hf.Record(address, size, hashlib.sha256(bytes(size)).hexdigest()))
        with patch.object(hf, "ROOT", self.root), patch.object(hf, "original_elf", return_value=(self.elf, "")), \
                patch.object(hf, "generate", return_value=[]), patch.object(hf, "sync", return_value=[]), \
                redirect_stdout(io.StringIO()) as out:
            self.assertEqual(hf.main(["--check"]), 0)
        self.assertIn("4 data ranges", out.getvalue())

    def test_bad_rows_and_ownership_name_the_line(self):
        for old, new in (("type: code", "type: bin"), ("asm,", "c,"), ("asm,", "asm, extra,"), ("0x30", "0x34"),
                         ("0x38", "0x30"), ("0x38", "0x28"), ("0x90", "0x91"),
                         ("data, globals", ".data, lib/sample"),
                         (".rodata, lib/sample", ".rodata, missing"),
                         ("# function", "\n      unsupported: true")):
            self.path.write_text(CONFIG.replace(old, new))
            with self.subTest(new=new), self.assertRaisesRegex(ValueError, r"yaml:"):
                self.read()
        self.path.write_text(CONFIG)
        self.source.unlink()
        with self.assertRaisesRegex(ValueError, "missing src/lib/sample.cpp"):
            self.read()

    def test_records_tile_both_sections_with_shared_shard(self):
        files = hf.data_files(self.elf, self.read())
        content, = files.values()
        self.assertEqual(content.count(hf.HEADER.encode()), 1)
        folder = self.root / "config/data"
        hf.sync(folder, files, True)
        parsed, records = hf.load_layout(self.functions, root=self.root)
        self.assertEqual(parsed.segments, self.read().segments)
        self.assertEqual([r.size for r in records.values()], [8, 8, 16, 8, 32])
        self.assertEqual(records[104].sha256, hashlib.sha256(bytes(range(56, 64))).hexdigest())
        self.sections[".data"].data = bytes(16)
        self.assertEqual(len(hf.sync(folder, hf.data_files(self.elf, parsed), False)), 1)
        self.path.write_text(CONFIG.replace("0x50", "0x54"))
        with self.assertRaisesRegex(ValueError, "differs from data manifest"):
            hf.load_layout(self.functions, root=self.root)

    def test_gaps_overlaps_and_elf_disagreement(self):
        folder = self.root / "config/data"
        files = hf.data_files(self.elf, self.read())
        for size in (4, 12):
            bad = {name: data.replace(b"size = 0x8", f"size = {size}".encode(), 1)
                   for name, data in files.items()}
            hf.sync(folder, bad, True)
            with self.assertRaisesRegex(ValueError, "gap, overlap"):
                hf.load_layout(self.functions, root=self.root)
        hf.sync(folder, files, True)
        self.sections[".rodata"].size += 4
        with self.assertRaisesRegex(ValueError, "disagrees with ELF"):
            hf.load_layout(self.functions, self.elf, self.root)

    def test_malformed_manifest_names_file(self):
        folder = self.root / "config/data"
        folder.mkdir()
        for bad in ("[[unknown]]", "data = []", "[[data]]\nsize = 1",
                    '[[data]]\nsize = 4\naddress = "0"\nsha256 = "bad"'):
            (folder / "broken.toml").write_text(bad)
            with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "broken.toml"):
                hf.load_layout(self.functions, root=self.root)
