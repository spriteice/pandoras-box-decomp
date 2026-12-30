from dataclasses import replace
import hashlib
from pathlib import Path
import sys
import unittest

from tests.elf_writer import DATA, RODATA, TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import elf32
import elf_writer
from hash_functions import Definition, Record
import matches

BASE = 64
FUNCTION = ("sample", 0, 8, 2, 1, TEXT)
EXTERNAL = ("other", 0, 0, 0, 1, 0)
SECTION = ("", 0, 0, 3, 0, TEXT)


def unit(code, symbols, rel=(), rela=(), markers=()):
    return matches.Unit(elf32.Elf(object_file(code, symbols, rel, rela)), markers)


def link(code, rel, symbols, target=EXTERNAL):
    obj = unit(code, [("sample", 0, len(code), 2, 1, TEXT), target], rel)
    return matches.relocate(obj.functions["sample"], BASE, obj, symbols)


class Relocations(unittest.TestCase):
    def test_jump_and_full_word_addends(self):
        opcode = 3 << 26
        code = words(opcode | 2, 3)
        result = link(code, [(0, 2, 4), (4, 2, 2)], {"other": Definition(BASE, True)})
        self.assertEqual(result, words(opcode | (BASE // 4 + 2), BASE + 3))

    def test_jump_with_negative_external_addend(self):
        opcode = 3 << 26
        result = link(words(opcode | ((1 << 26) - 1)), [(0, 2, 4)], {"other": Definition(BASE, True)})
        self.assertEqual(result, words(opcode | (BASE // 4 - 1)))

    def test_placeholder_prefixes_and_config_precedence(self):
        for prefix in ("func", "B", "D", "handler", "jtbl"):
            name = f"{prefix}_{BASE:08X}"
            target = (name, *EXTERNAL[1:])
            self.assertEqual(link(words(0), [(0, 2, 2)], {}, target), words(BASE))
            symbols = {name: Definition(BASE * 2, False)}
            self.assertEqual(link(words(0), [(0, 2, 2)], symbols, target), words(BASE * 2))

    def test_negative_low_half_and_multiple_lows(self):
        # The high addend is one, the low addend is negative. After adding
        # the symbol the low half wraps, with no extra carry into the high.
        opcode = 7 << 16
        code = words(opcode | 1, opcode | 0xfff0, opcode | 0xfff4)
        rel = [(0, 2, 5), (4, 2, 6), (8, 2, 6)]
        result = link(code, rel, {"other": Definition(BASE, False)})
        self.assertEqual(result, words(opcode | 1, opcode | (BASE - 16), opcode | (BASE - 12)))

    def test_high_carry_and_multiple_highs_in_table_order(self):
        # Highs listed before one low are all for its target.
        code = words(8, 1, 1)
        rel = [(4, 2, 5), (8, 2, 5), (0, 2, 6)]
        result = link(code, rel, {"other": Definition((1 << 15) - 4, False)})
        self.assertEqual(result, words((1 << 15) + 4, 2, 2))

    def pool(self, code, rel):
        section = ("", 0, 0, 3, 0, RODATA)
        size = matches.SIGN
        obj = matches.Unit(elf32.Elf(object_file(
            code, [FUNCTION, ("next", 8, len(code) - 8, 2, 1, TEXT), section], rel,
            rodata=bytes(size * 4))), ())
        return {name: [(r.offset, r.delta, r.partner) for r in part.relocations]
                for name, part in obj.functions.items()}

    def test_halves_pair_inside_their_own_function(self):
        # Table order as SN writes it: the high half of next's first string is
        # listed before sample's low half, and next's last low half follows
        # the high half of the far string. Each partner is an offset in the section.
        far = matches.SIGN + 4
        parts = self.pool(words(0, 0, 0, 1, far, 0),
                          [(0, 3, 5), (8, 3, 5), (4, 3, 6), (12, 3, 5), (16, 3, 6), (20, 3, 6)])
        self.assertEqual(parts["sample"], [(0, 0, 4), (4, 0, 0)])
        self.assertEqual(parts["next"], [(0, 0, 20), (4, far, 16), (8, far, 12), (12, 0, 8)])

    def test_low_without_its_own_target_needs_one_high(self):
        rel = [(8, 3, 5), (12, 3, 6), (16, 3, 5), (20, 3, 6), (24, 3, 6)]
        parts = self.pool(words(0, 0, 1, 4, 1, 8, 12), rel)
        self.assertEqual(parts["next"][-1], (16, (1 << 16) + 12, 16))
        with self.assertRaisesRegex(ValueError, "more than one high half"):
            self.pool(words(0, 0, 0, 4, 1, 8, 12), rel)
        # Two targets exactly 64 KB apart share a low half.
        with self.assertRaisesRegex(ValueError, "more than one high half"):
            self.pool(words(0, 0, 0, 4, 1, 4), rel[:4])

    def test_hi_requires_following_lo_for_same_symbol(self):
        symbols = {"other": Definition(BASE, True), "sample": Definition(BASE, True)}
        for rel in ([(0, 2, 5), (4, 1, 6)], [(4, 2, 6), (0, 2, 5)]):
            with self.assertRaisesRegex(ValueError, "HI16"):
                link(words(0, 0), rel, symbols)

    def test_section_relative_call_and_word_find_another_function(self):
        obj = unit(words(2, 8, 0), [FUNCTION, SECTION, ("next", 8, 4, 2, 0, TEXT)],
                   [(0, 2, 4), (4, 2, 2)])
        destination = BASE * 3
        result = matches.relocate(obj.functions["sample"], BASE, obj,
                                  {"next": Definition(destination, True, 4)})
        self.assertEqual(result, words(destination // 4, destination))

    def test_unresolved_section_data_type_and_jump_refusals(self):
        data = ("", 0, 0, 3, 0, DATA)
        for target, kind, config, message in [
            (EXTERNAL, 2, {}, "unknown"),
            (EXTERNAL, 3, {}, "unsupported"),
            (SECTION, 4, {}, "function start"),
            (data, 2, {}, "against .data"),
            (("other", 0, 4, 1, 1, DATA), 2, {"other": Definition(BASE, False)}, "against .data"),
            (EXTERNAL, 4, {"other": Definition(1 << 28, True)}, "out-of-range"),
        ]:
            with self.subTest(reason=message), self.assertRaisesRegex(ValueError, message):
                link(words(1), [(0, 2, kind)], config, target)
        obj = unit(words(1, 2), [FUNCTION, EXTERNAL], rela=[(0, 2, 2, -4)])
        with self.assertRaisesRegex(ValueError, "RELA"):
            matches.relocate(obj.functions["sample"], BASE, obj, {})


class Placement(unittest.TestCase):
    def test_padding_is_zero_and_less_than_alignment(self):
        self.assertEqual(matches.pad(words(1), 8), words(1, 0))
        self.assertEqual(matches.pad(words(1, 2), 8), words(1, 2))
        for code, size in [(words(1, 2), 16), (words(1), 12), (words(1, 2), 4), (words(1), 6), (words(1, 2), 12), (bytes(3), 4)]:
            with self.subTest(length=len(code), size=size), self.assertRaises(ValueError):
                matches.pad(code, size)

    def test_requires_sized_config_and_manifest_agreement(self):
        obj = unit(words(1, 2), [FUNCTION])
        records = {BASE: Record(BASE, 8, "0"*64)}
        for symbols in ({}, {"sample": Definition(BASE, True)},
                        {"sample": Definition(BASE, False, 8)}, {"sample": Definition(BASE, True, 4)},
                        {"sample": Definition(BASE + 8, True, 8)}):
            with self.assertRaises(ValueError):
                matches.placed(obj, "sample", symbols, records)

    def test_func_size_markers_and_unclaimed_code(self):
        marker = ("compiler", 0, 0, 0, 0, TEXT)
        code = words(1, 2)
        self.assertIn("sample", unit(code, [marker, FUNCTION], markers=["compiler"]).functions)
        for symbols in ([marker, FUNCTION], [("sample", 0, 8, 0, 1, TEXT)],
                        [("sample", 0, 0, 2, 1, TEXT)], [("sample", 0, 4, 2, 1, TEXT)],
                        [FUNCTION, FUNCTION], [("sample", 0, 12, 2, 1, TEXT)]):
            with self.assertRaises(ValueError):
                unit(code, symbols)

    def test_hash_or_disc_diagnostic(self):
        code = words(1, 2, 3)
        record = Record(BASE, len(code), hashlib.sha256(code).hexdigest())
        self.assertIsNone(matches.difference(record, code, None))
        self.assertIn("SHA-256", matches.difference(record, words(0, 2, 3), None))
        disc = elf32.Elf(object_file(words(0, 1, 0, 0), address=BASE - 4)).section(".text")
        self.assertEqual(matches.difference(record, code, disc),
                         "first differing word at +0x4 bytes, 2 words differ")


class UnitData(unittest.TestCase):
    def setUp(self):
        self.symbols = {"sample": Definition(BASE, True, 8),
                        "next": Definition(BASE*2, True, 8)}
        self.segments = {".rodata": matches.unit_layout.Segment(0, 256, 272, ".rodata", "test"),
                         ".data": matches.unit_layout.Segment(0, 512, 520, ".data", "test")}
        self.records = {s.address: Record(s.address, s.end-s.address, "0"*64)
                        for s in self.segments.values()}

    def compile(self, offset=20, **options):
        symbols = [FUNCTION, ("next", 16, 8, 2, 1, TEXT), SECTION, ("", 0, 0, 3, 0, RODATA),
                   ("value", 4, 4, 1, 1, DATA)]
        binary = object_file(words(0, 4, 0, 0, 1, 2), symbols, [(0, 4, 5), (4, 4, 6)],
                             rodata=words(offset), data=words(0, 3),
                             data_rel=[(0, 5, 2), (4, 4, 2)], **options)
        obj = matches.Unit(elf32.Elf(binary), ())
        obj.bind("test", self.segments)
        return obj

    def test_code_and_data_addresses_and_interior_of_second_function(self):
        obj = self.compile(rodata_rel=[(0, 3, 2)])
        code = matches.relocate(obj.functions["sample"], BASE, obj, self.symbols)
        self.assertEqual(code, words(0, 260))
        self.assertEqual(matches.placed_data(obj, ".data", self.symbols, self.records)[1],
                         words(516, 259))
        self.assertEqual(matches.placed_data(obj, ".rodata", self.symbols, self.records)[1],
                         words(BASE*2 + 4, 0, 0, 0))

    def test_offsets_in_padding_or_outside_text_fail(self):
        for offset in (8, 12, 24):
            obj = self.compile(offset, rodata_rel=[(0, 3, 2)])
            with self.subTest(offset=offset), self.assertRaisesRegex(ValueError, "outside compiled"):
                matches.placed_data(obj, ".rodata", self.symbols, self.records)

    def test_relocation_and_section_refusals(self):
        for rel, reason in [([(0, 3, 5)], "expected R_MIPS_32"),
                            ([(0, 3, 2)]*2, "duplicate"), ([(4, 3, 2)], "invalid")]:
            with self.subTest(rel=rel), self.assertRaisesRegex(ValueError, reason):
                self.compile(rodata_rel=rel)
        for section, kind in [(".bss", 1), (".data", 8), (".rodata", 8), (".sbss", 8),
                              (".gnu.linkonce.d.name", 1), (".other", 1)]:
            with self.assertRaisesRegex(ValueError, "allocated section " + section):
                self.compile(extra=[(section, kind, 2, bytes(4))])
        with self.assertRaisesRegex(ValueError, "empty .rodata"):
            matches.Unit(elf32.Elf(object_file(words(0, 0), [FUNCTION], rodata_rel=[(0, 1, 2)])), ())
        obj = self.compile()
        with self.assertRaisesRegex(ValueError, "differs from data manifest"):
            matches.placed_data(obj, ".rodata", self.symbols, {})
        with self.assertRaisesRegex(ValueError, "add a .rodata entry for test"):
            obj.bind("test", {".data": self.segments[".data"]})
        with self.assertRaisesRegex(ValueError, "alignment"):
            obj.bind("test", {**self.segments, ".rodata": Definition(257, False)})

    def test_whole_bss_references_and_refusals(self):
        section = ("", 0, 0, 3, 0, elf_writer.BSS)
        binary = object_file(words(0, 1), [FUNCTION, section], [(0, 2, 5), (4, 2, 6)],
                             bss=bytes(2), data_align=1)
        obj = matches.Unit(elf32.Elf(binary), ())
        obj.bind("test", {".bss": matches.unit_layout.Segment(0, 257, 259, ".bss", "test")})
        self.assertEqual(matches.relocate(obj.functions["sample"], BASE, obj, {}), words(0, 258))
        self.assertEqual(obj.data[".bss"].code, bytes(2))
        with self.assertRaisesRegex(ValueError, "relocation in .bss"):
            self.compile(bss=bytes(4), bss_rel=[(0, 1, 2)])
        with self.assertRaisesRegex(ValueError, "unsupported common storage"):
            unit(words(0, 0), [FUNCTION, ("common", 4, 4, 1, 1, elf32.SHN_COMMON)])

    def test_padding_is_only_to_a_possible_alignment(self):
        obj = self.compile()
        for size in (0, 12, 20, 32):
            obj.segments[".rodata"] = replace(obj.segments[".rodata"], end=256+size)
            records = {256: Record(256, size, "0"*64)}
            with self.subTest(size=size), self.assertRaisesRegex(ValueError, "padding"):
                matches.placed_data(obj, ".rodata", self.symbols, records)
