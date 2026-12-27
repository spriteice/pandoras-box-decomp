from pathlib import Path
import sys
import unittest

from tests.elf_writer import TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import elf32


class Reader(unittest.TestCase):
    def test_sections_local_symbols_and_both_relocation_formats(self):
        data = object_file(words(1, 2), [("local", 4, 4, 2, 0, TEXT)],
                           [(0, 1, 4)], [(4, 1, 2, -8)])
        obj = elf32.Elf(data)
        text = obj.section(".text")
        self.assertEqual((text.index, text.type, text.flags, text.size, text.align, text.entsize),
                         (TEXT, 1, 6, 8, 4, 0))
        self.assertEqual(text.data, data[text.offset:text.offset + 8])
        self.assertEqual(obj.symbols[1], elf32.Symbol("local", 4, 4, 2, 0, TEXT))
        self.assertEqual(obj.relocations, [elf32.Relocation(TEXT, 0, 4, 1, None),
                                           elf32.Relocation(TEXT, 4, 2, 1, -8)])

    def test_nobits_zeros_in_memory_only(self):
        def binary(size):
            return object_file(words(1), bss=b"x"*size)

        self.assertEqual(len(binary(1)), len(binary(256)))
        section = elf32.Elf(binary(15)).section(".bss")
        self.assertEqual((section.type, section.size, section.data), (elf32.SHT_NOBITS, 15, bytes(15)))

    def test_rejects_wrong_header_truncation_and_bad_indices(self):
        good = object_file(words(1))
        for offset in (0, 4, 5, 18, 50):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                elf32.Elf(good[:offset] + b"\xff" + good[offset+1:])
        for bad in (good[:30], good[:-1], object_file(words(1), rel=[(0, 2, 4)]),
                    object_file(words(1), [("bad", 0, 4, 2, 1, 20)])):
            with self.assertRaises(ValueError):
                elf32.Elf(bad)

    def test_executable_address_and_missing_section(self):
        obj = elf32.Elf(object_file(words(0), address=64, executable=True))
        self.assertEqual(obj.section(".text").address, 64)
        with self.assertRaisesRegex(ValueError, "expected one"):
            obj.section(".missing")
