from contextlib import redirect_stdout
from dataclasses import replace
import hashlib
import io
import os
from pathlib import Path
import shutil
import sys
import tempfile
import time
import unittest
from unittest.mock import Mock, patch

from tests.elf_writer import DATA, RODATA, TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_behaviour as cb
import check_matches as cm
import elf32
from elf_writer import BSS
import hash_functions as hf
import matches as m
import unit_fixture
import unit_layout as layout
import unit_pieces as up

BASE, CONST = 64, 256
A = ("a", 0, 8, 2, 1, TEXT)
B = ("b", 8, 8, 2, 0, TEXT)
SECTION = ("", 0, 0, 3, 0, RODATA)
LITERAL = ("$LC1", 0, 0, 0, 0, RODATA)
SYMBOLS = {"a": hf.Definition(BASE, True, 8), "b": hf.Definition(BASE+8, True, 8)}
HI, LO = m.R_MIPS_HI16, m.R_MIPS_LO16
PAIR = [(0, 2, HI), (4, 2, LO)]


def unit(*args, **kwargs):
    return m.Unit(elf32.Elf(object_file(*args, **kwargs)), ())


def original(code, rodata=b"", address=CONST, **options):
    return elf32.Elf(object_file(code, executable=True, address=BASE, rodata=rodata,
                                 addresses={RODATA: address, DATA: CONST*2}, **options))


def seg(addr, size=8, kind="cpp"):
    return layout.Segment(addr-BASE, addr, addr+size, kind, f"test/{addr:08X}")


def cut(*segments):
    return layout.Cut("test", range(BASE, 2*BASE), BASE+32, BASE+56, list(segments), (seg(BASE+8, 8, "asm"),))


def plan(data=b"abc\0", extra=(), size=4, code=words(0, 0)):
    obj = unit(code, [A, SECTION, LITERAL, *extra], PAIR, rodata=data)
    return up.Plan(obj, cut(seg(BASE), seg(CONST, size, ".rodata")), SYMBOLS)


class Pieces(unittest.TestCase):
    def test_cross_function_pairs_carry_and_rewritten_objects(self):
        # The first low belongs to b. Removing the section offset takes
        # the carry out of both high halves. Final placement adds it back.
        size = m.SIGN
        address = size * 3
        symbols = dict(SYMBOLS, pool=hf.Definition(size, False))
        binary = unit(words(1, size+4, 1, size+4),
                      [A, B, SECTION, ("pool", 0, size, 1, 1, RODATA),
                       ("$LC2", size, 0, 0, 0, RODATA), ("$LM7", 4, 0, 0, 0, TEXT)],
                      [(0, 3, HI), (12, 3, LO), (8, 3, HI), (4, 3, LO)],
                      rodata=bytes(size)+words(2, 3), flags=123,
                      extra=[(".mdebug", 1, 0, words(2)), (".reginfo", 1, 0, words(3))])
        spec = cut(seg(BASE), seg(BASE+8), seg(size, size, ".rodata"), seg(address, 8, ".rodata"))
        p = up.Plan(binary, spec, symbols)
        code = words(2, size+4)*2
        disc = original(code, bytes(size*2)+words(2, 3), size)
        placed = p.verified(disc)
        self.assertEqual(p.rows(), [dict(address=address, first="a")])
        for s in spec.segments[:2]:
            obj = elf32.Elf(up.object_file(placed, s, symbols))
            self.assertEqual(obj.flags, binary.obj.flags)
            self.assertFalse({".reginfo", ".mdebug"} & {s.name for s in obj.sections})
            self.assertEqual(obj.section(".text").data, words(0, 4))
            self.assertEqual([r.type for r in obj.relocations], [HI, LO])
            self.assertTrue(all(obj.symbols[r.symbol].name for r in obj.relocations))
            rebuilt = m.Unit(obj, ())
            part, = rebuilt.functions.values()
            self.assertEqual(m.relocate(part, s.address, rebuilt, symbols), code[:8])
        with self.assertRaisesRegex(ValueError, "inconsistent"):
            p.derive(original(code[:12]+words(size+8), address=size))

    def test_highs_go_where_gnu_as_puts_them(self):
        def entries(kinds, delta=0):
            return [m.Fixup(4*i, {"H": HI, "L": LO, "J": m.R_MIPS_26}[kind], "array", None, None, delta=delta)
                    for i, kind in enumerate(kinds)]

        # GNU as 2.42 gives these orders for the same sequences.
        for kinds, expected in (
                ("HLHL", [0, 1, 2, 3]),     # each keeps its own low
                ("HHL", [1, 0, 2]),         # two highs share one low
                ("HLLH", [0, 1, 3, 2]),     # a late high takes a free low
                ("HLHLH", [0, 4, 1, 2, 3]),  # or joins the first
                ("HJHJLL", [1, 3, 0, 4, 2, 5])):
            relocs = entries(kinds)
            for order in (relocs, relocs[::-1]):
                self.assertEqual([r.offset // 4 for r in up.ordered(order)], expected, kinds)
        with self.assertRaisesRegex(ValueError, "no matching LO16"):
            list(up.ordered(entries("H") + entries("JL", delta=4)[1:]))

    def test_weak_inline_and_ordinary_share_one_range_only_when_contiguous(self):
        inline = ("b", 8, 8, 2, elf32.STB_WEAK, TEXT)
        binary = unit(words(1, 2, 3, 4), [A, inline])
        defs = dict(SYMBOLS, b=hf.Definition(BASE+40, True, 8))
        spec = cut(seg(BASE), seg(BASE+40))
        placed = up.Plan(binary, spec, defs).place()
        obj = elf32.Elf(up.object_file(placed, spec.segments[-1], defs))
        self.assertEqual(obj.symbols[1].binding, elf32.STB_WEAK)
        self.assertEqual(obj.section(".text").data, words(3, 4))
        with self.assertRaisesRegex(ValueError, "uncovered"):
            up.Plan(binary, cut(seg(BASE, 48)), defs).place()

    def test_local_function_promoted_and_interior_table_addend(self):
        obj = unit(words(2, 0, 1, 2), [A, B, ("", 0, 0, 3, 0, TEXT),
                                      ("$L7", 0, 0, 0, 0, RODATA)], [(0, 3, 4)],
                   rodata=words(12), rodata_rel=[(0, 3, 2)])
        spec = cut(seg(BASE), seg(BASE+8), seg(CONST, 4, ".rodata"))
        p = up.Plan(obj, spec, SYMBOLS)
        p.recorded([dict(address=CONST, first="")])
        placed = p.place()
        first, second, table = [elf32.Elf(up.object_file(placed, s, SYMBOLS)) for s in spec.segments]
        self.assertEqual(first.section(".text").data, words(0, 0))
        self.assertEqual(first.symbols[first.relocations[0].symbol].name, "b")
        self.assertEqual(second.symbols[1].binding, elf32.STB_GLOBAL)
        self.assertEqual(table.section(".rodata").data, words(4))
        self.assertEqual(table.symbols[table.relocations[0].symbol].name, "b")

    def test_piece_section_alignment_and_gap_diagnostics(self):
        p = plan(size=16)
        placed = p.verified(original(words(0, CONST), b"abc\0"+bytes(12)))
        for s in p.cut.segments:
            binary = elf32.Elf(up.object_file(placed, s, SYMBOLS))
            section = binary.section(s.section)
            self.assertEqual(section.offset % section.align, 0)
        bad = up.Plan(unit(words(1, 2), [A]), cut(seg(BASE, 16)),
                      {"a": hf.Definition(BASE, True, 16)})
        with self.assertRaisesRegex(ValueError, "a: .*padding"):
            bad.place()
        for code, labels in [(words(1, 2, 0, 0), [A]),
                             (words(1, 2, 0, 0, 1, 2), [A, ("b", 16, *B[2:])])]:
            with self.assertRaisesRegex(ValueError, "gap|padding"):
                up.Plan(unit(code, labels), cut(), SYMBOLS)

    def test_global_data_points_into_local_constant(self):
        obj = unit(words(1, 2), [A, SECTION, LITERAL, ("ptr", 0, 4, 1, 1, DATA)],
                   rodata=b"abc\0", data=words(1), data_rel=[(0, 2, 2)])
        spec = cut(seg(BASE), seg(CONST, 4, ".rodata"), seg(CONST*2, 4, ".data"))
        with self.assertRaisesRegex(ValueError, "ptr"):
            up.Plan(obj, spec, SYMBOLS)
        p = up.Plan(obj, spec, dict(SYMBOLS, ptr=hf.Definition(CONST*2, False)))
        placed = p.verified(original(words(1, 2), b"abc\0", data=words(CONST+1)))
        self.assertEqual(p.rows(), [dict(address=CONST, first="")])
        obj = elf32.Elf(up.object_file(placed, spec.segments[-1], p.symbols))
        self.assertEqual(obj.section(".data").data, words(1))
        self.assertEqual(obj.symbols[1].name, "ptr")

    def test_table_goes_only_where_config_places_it(self):
        # Two methods, then the zero terminator. No code here loads the table.
        name = "_vt$4Case"
        table = (name, 0, 32, 1, elf32.STB_WEAK, RODATA)
        obj = unit(words(1, 2, 3, 4), [A, B, table], rodata=bytes(32), rodata_rel=[(12, 1, 2), (20, 2, 2)])
        spans = seg(BASE), seg(BASE+8), seg(CONST, 32, ".rodata")
        with self.assertRaisesRegex(ValueError, "add data address"):
            up.Plan(obj, cut(*spans), SYMBOLS)
        code = words(0, 0, 0, BASE, 0, BASE+8, 0, 0)
        disc = original(words(1, 2, 3, 4), code + code[:12] + words(BASE+8) + code[16:])

        def place(address, span):
            symbols = dict(SYMBOLS, **{name: hf.Definition(address, False)})
            p = up.Plan(obj, cut(*spans[:2], span), symbols)
            self.assertEqual(p.rows(), [])
            return elf32.Elf(up.object_file(p.verified(disc), span, symbols))

        binary = place(CONST, spans[-1])
        self.assertEqual([binary.symbols[r.symbol].name for r in binary.relocations], ["a", "b"])
        for address, span, problem in [(CONST+32, spans[-1], "outside test ranges"),
                                       (CONST+8, spans[-1], "uncovered range"),
                                       (CONST+32, seg(CONST+32, 32, ".rodata"), "differs from disc")]:
            with self.subTest(problem), self.assertRaisesRegex(ValueError, problem):
                place(address, span)

    def test_bss_sized_local_labels_piece_and_missing_range(self):
        obj = unit(words(0, 1), [A, ("", 0, 0, 3, 0, BSS), ("ch.3", 0, 1, 0, 0, BSS),
                                ("next.4", 1, 1, 0, 0, BSS)],
                   [(0, 2, 2), (4, 2, 2)], bss=bytes(2), data_align=1)
        span = seg(CONST+1, 2, ".bss")
        disc = elf32.Elf(object_file(words(CONST+1, CONST+2), executable=True, address=BASE,
                                     bss=bytes(3), addresses={BSS: CONST}))
        p = up.Plan(obj, cut(seg(BASE)), SYMBOLS)
        p.derive(disc)
        with self.assertRaisesRegex(ValueError, r"ch.3.*add \{ type: .bss, vram: 0x101, name: test/00000101 \}"):
            p.place()
        p.cut.segments.append(span)
        placed = p.verified(disc)
        piece = elf32.Elf(up.object_file(placed, span, SYMBOLS))
        section = piece.section(".bss")
        self.assertEqual((section.type, section.size, section.align, section.flags), (elf32.SHT_NOBITS, 2, 1, 3))
        self.assertEqual(piece.relocations, [])
        self.assertEqual(piece.symbols[1:], [elf32.Symbol(f"D_{CONST+i+1:08X}", i, 1, elf32.STT_NOTYPE,
                                                         elf32.STB_GLOBAL, section.index) for i in range(2)])

    def test_sized_notype_only_for_named_local_bss(self):
        for section, name, size, binding in [(DATA, "item", 4, 0), (RODATA, "item", 4, 0),
                                            (BSS, "", 4, 0), (BSS, "item", 4, 1), (BSS, "$LC1", 0, 0)]:
            key = {DATA: "data", RODATA: "rodata", BSS: "bss"}[section]
            obj = unit(words(0, 0), [A, (name, 0, size, 0, binding, section)], PAIR, **{key: bytes(4)})
            with self.subTest(key, name=name), self.assertRaisesRegex(ValueError, "unsupported constant"):
                up.Plan(obj, cut(), SYMBOLS)

    def test_unreferenced_bss_has_no_predecessor_fallback(self):
        obj = unit(words(0, 0), [A, ("value.3", 0, 4, 0, 0, BSS), ("guard.4", 4, 4, 0, 0, BSS)],
                   PAIR, bss=bytes(8))
        with self.assertRaisesRegex(ValueError, "guard.4: unreferenced .bss.*no disc bytes"):
            up.Plan(obj, cut(seg(BASE), seg(CONST, 8, ".bss")), SYMBOLS)

    def test_writable_order_across_ranges_before_sorting(self):
        for key, section in [(".data", DATA), (".bss", BSS), (".rodata", RODATA)]:
            obj = unit(words(0, 4), [A, ("", 0, 0, 3, 0, section), ("first", 0, 4, 1, 0, section),
                                    ("second", 4, 4, 1, 0, section)],
                       [(0, 2, 2), (4, 2, 2)], **{key[1:]: bytes(8)})
            p = up.Plan(obj, cut(seg(BASE), seg(CONST, 4, key), seg(CONST+4, 4, key)), SYMBOLS)
            p.recorded([dict(first="a", address=CONST+i) for i in (4, 0)])
            if key == ".rodata":
                p.place()
            else:
                with self.subTest(key), self.assertRaisesRegex(ValueError, "second: out of order after first"):
                    p.place()

    def test_unreferenced_after_predecessor_requires_disc_bytes(self):
        p = plan(b"abc\0xyz\0", [("$LC2", 4, 0, 0, 0, RODATA)], size=8)
        p.verified(original(words(0, CONST), b"abc\0xyz\0"))
        self.assertEqual(p.rows()[-1], dict(address=CONST+4, first=""))
        with self.assertRaisesRegex(ValueError, r"\$LC2.*disc"):
            p.verified(original(words(0, CONST), b"abc\0xyw\0"))
        first = unit(words(0, 0), [A, LITERAL], rodata=b"xyz\0")
        with self.assertRaisesRegex(ValueError, r"\$LC1.*predecessor"):
            up.Plan(first, p.cut, SYMBOLS).derive(original(words(0, 0)))

    def test_derive_refuses_other_instruction_changes_and_unclaimed_data(self):
        with self.assertRaisesRegex(ValueError, "a: differs outside"):
            plan().derive(original(words(1 << 16, CONST)))
        with self.assertRaisesRegex(ValueError, r"\$LC1.*add \[.*\.rodata, test/00000108"):
            plan().verified(original(words(0, CONST+8), bytes(12)))
        with self.assertRaisesRegex(ValueError, r"\$LC1.*disc"):
            plan().verified(original(words(0, CONST), b"bad\0"))

    def test_record_validation_and_roundtrip(self):
        p = plan()
        for rows in (None, [], [{}, {}], [dict(first="b", address=CONST)],
                     [dict(first="a", address=True)]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                p.recorded(rows)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "config").mkdir()
            p.derive(original(words(0, CONST)))
            (root / up.CONSTANTS).write_bytes(up.render({"test": p.rows()}))
            linked = up.bind(p.unit, "test", p.cut, SYMBOLS, root)
            self.assertEqual(m.relocate(linked.functions["a"], BASE, linked, SYMBOLS), words(0, CONST))

    def test_coverage_padding_overlap_and_empty_ranges(self):
        for spec, message in [
                (cut(seg(BASE+8)), "a outside"),
                (cut(seg(BASE, 16)), "uncovered"),
                (cut(seg(BASE), seg(BASE+8)), "uncovered range"),
                (cut(seg(BASE, 4)), "overlap")]:
            with self.subTest(spec=spec), self.assertRaisesRegex(ValueError, message):
                up.Plan(unit(words(1, 2), [A]), spec, SYMBOLS).place()
        for length in (20, 24, 32):
            p = plan(size=length)
            p.recorded([dict(address=CONST, first="a")])
            with self.assertRaisesRegex(ValueError, "uncovered data"):
                p.place()
        with self.assertRaisesRegex(ValueError, "overlap"):
            plan(b"abc\0xyz\0").verified(original(words(0, CONST), b"abc\0"))
        p = plan(b"abc\0xyz\0", [("$LC2", 4, 0, 0, 0, RODATA)], size=8)
        p.recorded([dict(address=CONST, first="a"), dict(address=CONST, first="")])
        with self.assertRaisesRegex(ValueError, "overlap"):
            p.place()
        plan(size=16).verified(original(words(0, CONST), b"abc\0"+bytes(12)))

    def test_only_zero_padding_before_next_constant_may_be_cut(self):
        spec = cut(seg(BASE), seg(CONST, 8, ".rodata"))
        for gap in (bytes(4), words(1)):
            binary = unit(words(0, 8), [A, SECTION, LITERAL, ("$LC2", 8, 0, 0, 0, RODATA)],
                          [(0, 2, 2), (4, 2, 2)], rodata=b"abc\0"+gap+b"xyz\0")
            p = up.Plan(binary, spec, SYMBOLS)
            disc = original(words(CONST, CONST+4), b"abc\0xyz\0")
            if any(gap):
                with self.assertRaisesRegex(ValueError, "nonzero"):
                    p.verified(disc)
            else:
                p.verified(disc)

    def test_float_before_padding_is_not_a_string(self):
        # The lowest float has no zero byte, and the next constant is 8-byte aligned.
        lowest = b"\xff\xff\x7f\xff"
        binary = unit(words(0, 8), [A, SECTION, LITERAL, ("$LC2", 8, 0, 0, 0, RODATA)],
                      [(0, 2, 2), (4, 2, 2)], rodata=lowest+bytes(4)+b"xyz\0")
        spec = cut(seg(BASE), seg(CONST, 8, ".rodata"))
        up.Plan(binary, spec, SYMBOLS).verified(
            original(words(CONST, CONST+4), lowest+b"xyz\0"))

    def test_order_region_and_inline_tail(self):
        raw = unit(words(1, 2)*2, [A, B])
        for first, second in [(8, 0), (40, 8), (0, 32), (0, 56), (0, 64)]:
            defs = {"a": hf.Definition(BASE+first, True, 8), "b": hf.Definition(BASE+second, True, 8)}
            with self.subTest(first=first, second=second), self.assertRaisesRegex(ValueError, "b:"):
                up.Plan(raw, cut(), defs)
        defs = {"a": hf.Definition(BASE+48, True, 8), "b": hf.Definition(BASE+40, True, 8)}
        up.Plan(raw, cut(seg(BASE+40, 16)), defs).place()

    def test_refuse_unknown_labels_sections_initialisers_and_bad_storage(self):
        for label in ("$LX1", "other"):
            with self.assertRaisesRegex(ValueError, "named FUNC"):
                unit(words(1, 2), [A, (label, 4, 0, 0, 0, TEXT)])
        for name in ("_GLOBAL_$I$random", "__static_initialization_and_destruction_0"):
            with self.assertRaisesRegex(ValueError, "all global objects"):
                unit(words(1, 2), [(name, *A[1:])])
        with self.assertRaisesRegex(ValueError, "allocated section .sbss"):
            unit(words(1, 2), [A], extra=[(".sbss", 8, 2, words(0))])
        for symbols, reason in [([], "missing first"), ([LITERAL, LITERAL], "overlapping"),
                                ([("other", 0, 0, 0, 0, RODATA)], "unsupported constant")]:
            with self.assertRaisesRegex(ValueError, reason):
                up.Plan(unit(words(1, 2), [A, *symbols], rodata=words(1)), cut(), SYMBOLS)


class Dropped(unittest.TestCase):
    """b is a compiled function that the original's linker removed."""
    def setUp(self):
        self.spec = replace(cut(seg(BASE)), dropped=frozenset("b"))
        self.symbols = {"a": SYMBOLS["a"]}

    def plan(self, relocations=(), spec=None, symbols=None, extra=(), **data):
        # Symbol 3 is the .text section.
        obj = unit(words(1, 2, 3, 4), [A, B, ("", 0, 0, 3, 0, TEXT), *extra], relocations, **data)
        return up.Plan(obj, spec or self.spec, symbols or self.symbols)

    def test_listed_function_leaves_no_trace_in_the_pieces(self):
        # Its own call and constant stay behind with it. The constant has no other user.
        obj = unit(words(1, 2, 0, 0), [A, B, SECTION, LITERAL], [(8, 1, m.R_MIPS_26), (12, 4, m.R_MIPS_32)],
                   rodata=b"abc\0")
        spec = replace(self.spec, segments=[seg(BASE), seg(CONST, 4, ".rodata")])
        p = up.Plan(obj, spec, self.symbols)
        self.assertEqual([(c.name, c.users) for c in p.constants], [("$LC1", [])])
        p.recorded([dict(address=CONST, first="")])
        placed = p.place()
        self.assertEqual(list(placed.functions), ["a"])
        self.assertEqual(set(placed.dropped), {"b"})
        names = [s.name for s in elf32.Elf(up.object_file(placed, spec.segments[0], self.symbols)).symbols]
        self.assertNotIn("b", names)

    def test_unlisted_function_is_refused(self):
        with self.assertRaisesRegex(ValueError, "add b with address"):
            self.plan(spec=cut(seg(BASE)))

    def test_any_reference_is_refused(self):
        jump, word = m.R_MIPS_26, m.R_MIPS_32
        table = ("table", 0, 4, 1, 1, RODATA)
        symbols = dict(self.symbols, table=hf.Definition(CONST, False))
        for name, args in [
                ("a", dict(relocations=[(0, 2, jump)])),
                ("b", dict(relocations=[(8, 2, jump)])),
                ("table", dict(extra=[table], rodata=words(0), rodata_rel=[(0, 2, word)])),
                # Through the section, even into the middle of the function.
                ("table", dict(extra=[table], rodata=words(12), rodata_rel=[(0, 3, word)]))]:
            with self.subTest(args), self.assertRaisesRegex(ValueError, f"b: dropped.* but {name} refers"):
                self.plan(symbols=symbols, **args)

    def test_references_after_a_dropped_function_find_their_target(self):
        # a is first in the object. The table refers into b, by its section offset.
        table = ("table", 0, 4, 1, 1, RODATA)
        symbols = {"b": SYMBOLS["b"], "table": hf.Definition(CONST, False)}
        spec = replace(cut(seg(BASE+8), seg(CONST, 4, ".rodata")), dropped=frozenset("a"))
        p = self.plan(spec=spec, symbols=symbols, extra=[table], rodata=words(12),
                      rodata_rel=[(0, 3, m.R_MIPS_32)])
        rel, = p.place().data[spec.segments[1].name].relocations
        self.assertEqual((rel.name, rel.delta), ("b", 4))

    def test_address_pair_split_with_a_dropped_function(self):
        # SN's assembler can list a's high half before the low half of b.
        spec = replace(self.spec, segments=[seg(BASE), seg(CONST, 4, ".rodata")])
        rel = [(0, 3, HI), (12, 3, LO), (4, 3, LO)]

        def derive(table, low):
            obj = unit(words(0, 0, 0, 0), [A, B, SECTION, LITERAL], table, rodata=b"abc\0")
            p = up.Plan(obj, spec, self.symbols)
            p.derive(original(words(0, low, 0, 0), b"abc\0"))
            return p.rows()

        self.assertEqual(derive(rel, CONST), [dict(address=CONST, first="a")])
        with self.assertRaisesRegex(ValueError, "cannot derive .LC1 without a pair"):
            derive(rel[:2], 0)

    def test_function_with_an_address_is_refused(self):
        with self.assertRaisesRegex(ValueError, "b: dropped.*has an address"):
            self.plan(symbols=SYMBOLS)

    def test_code_found_in_the_original_is_refused(self):
        self.plan().verified(original(words(1, 2, 3, 5, 0, 3, 4, 0)))
        with self.assertRaisesRegex(ValueError, f"b: dropped.*original has it at {BASE+16:#x}"):
            self.plan().verified(original(words(1, 2, 0, 0, 3, 4)))

    def test_match_check_drops_it_and_reports_an_unused_entry(self):
        records = {BASE: hf.Record(BASE, 8, hashlib.sha256(words(1, 2)).hexdigest())}
        without = unit(words(1, 2), [A])
        held = unit(words(1, 2, 3, 4), [A, B])
        for normal, near, problems in [(held, None, 0), (held, held, 0), (without, held, 0),
                                       (without, None, 1), (without, without, 1)]:
            check = cm.Check(self.symbols, records, units={"test": self.spec})
            compiler = Mock()
            compiler.compile.side_effect = [(normal, near is not None), (near, False)]
            with self.subTest(problems=problems), patch.object(up.tomllib, "loads", return_value={"test": []}):
                self.assertEqual(check.unit("src/test.cpp", compiler),
                                 ["src/test.cpp: b: unused dropped entry in config/units.toml"]*problems)
            self.assertEqual((check.totals.matched, check.totals.near), (1, 0))


class Near(unittest.TestCase):
    def setUp(self):
        self.normal = unit(words(1, 2), [A])
        self.spec = cut(seg(BASE))
        self.base = up.Plan(self.normal, self.spec, SYMBOLS).place()
        self.disc = original(words(1, 2, 0, CONST), b"abc\0")
        self.cfg = cb.b.Config(CONST+48, range(CONST+16, CONST+32), CONST+32,
                               (range(CONST+64, CONST+80),), 1, 2, 3, range(CONST+80, CONST+96))

    def extra(self, high=0, data=b"abc\0"):
        return unit(words(1, 2, high, 0), [A, B, SECTION, LITERAL],
                    [(8, 3, HI), (12, 3, LO)], rodata=data)

    def test_mask_only_unrecorded_fields_and_defer_in_ci(self):
        records = {addr: hf.Record(addr, 8, hashlib.sha256(code).hexdigest())
                   for addr, code in [(BASE, words(1, 2)), (BASE+8, words(0, CONST))]}
        for disc, high, expected in [(self.disc, 0, 0), (self.disc, 1 << 16, 1), (None, 0, 1)]:
            check = cm.Check(SYMBOLS, records, disc, units={"test": self.spec})
            compiler = Mock()
            builds = [(self.normal, True)]
            if disc:
                builds.append((self.normal, False))
            compiler.compile.side_effect = [*builds, (self.extra(high), False)]
            with patch.object(up.tomllib, "loads", return_value={"test": []}), redirect_stdout(io.StringIO()) as out:
                problems = check.unit("src/test.cpp", compiler)
            self.assertEqual(check.totals.near, expected)
            self.assertEqual(check.totals.matched, 1)
            if not expected:
                self.assertIn("remove the NONMATCHING guard", problems[0])
            else:
                self.assertEqual(problems, [])
            self.assertEqual("--disc" in out.getvalue(), not disc)

    def test_cut_rejects_raw_skip_asm_changes(self):
        record = hf.Record(BASE, 8, "0"*64)
        check = cm.Check(SYMBOLS, {BASE: record}, original(words(1, 2)), units={"test": self.spec})
        compiler = Mock()
        compiler.compile.side_effect = [(self.normal, False), (unit(words(1, 3), [A]), False)]
        with patch.object(up.tomllib, "loads", return_value={"test": []}):
            with self.assertRaisesRegex(ValueError, "SKIP_ASM"):
                check.unit("src/test.cpp", compiler)

    def test_near_requires_assembly_range(self):
        with self.assertRaisesRegex(ValueError, "b: near miss"):
            up.Plan(self.extra(), replace(self.spec, assembly=()), SYMBOLS).near(self.base)

    def test_shared_normal_constant_stays_known_after_insertion(self):
        p = plan()
        base = p.verified(original(words(0, CONST), b"abc\0"))
        extra = unit(words(0, 8, 0, 8), [A, B, SECTION, LITERAL, ("$LC2", 8, 0, 0, 0, RODATA)],
                     [(0, 3, HI), (4, 3, LO), (8, 3, HI), (12, 3, LO)], rodata=b"new\0"+bytes(4)+b"abc\0")
        near = up.Plan(extra, p.cut, SYMBOLS).near(base)
        self.assertEqual(m.relocate(near.functions["b"], BASE+8, near, SYMBOLS), words(0, CONST))
        self.assertEqual(near.unknown, {"$LC1"})

    def test_shared_statics_follow_users_without_writable_overlays(self):
        for section, key in [(BSS, ".bss"), (DATA, ".data")]:
            data = {key[1:]: bytes(4)}
            label = ("value.3", 0, 4, 1, 0, section)
            normal = unit(words(0, 0), [A, label], PAIR, **data)
            spec = cut(seg(BASE), seg(CONST, 4, key))
            p = up.Plan(normal, spec, SYMBOLS)
            p.recorded([dict(first="a", address=CONST)])
            extra = unit(words(0, 0)*2, [A, ("value.9", *label[1:]), B],
                         PAIR+[(8, 2, HI), (12, 2, LO)], **data)
            near = up.Plan(extra, spec, SYMBOLS).near(p.place(), cb.Storage(self.disc, self.cfg))
            candidate = cb.placed(near, "b", SYMBOLS)
            self.assertEqual(candidate.code, words(0, CONST))
            self.assertEqual(candidate.overlays, ())

    def test_no_scratch_for_new_writable_items(self):
        for section, key in [(BSS, "bss"), (DATA, "data")]:
            extra = unit(words(1, 2, 0, 0), [A, B, ("new.3", 0, 4, 1, 0, section)],
                         [(8, 3, HI), (12, 3, LO)], **{key: bytes(4)})
            with self.subTest(key), self.assertRaisesRegex(ValueError, "new.3: unknown address for writable"):
                up.Plan(extra, self.spec, SYMBOLS).near(self.base, cb.Storage(self.disc, self.cfg))

    def test_behaviour_unique_aligned_string_and_disjoint_scratch(self):
        def place(data):
            return up.Plan(self.extra(data=data), self.spec, SYMBOLS).near(self.base, storage)

        disc = original(words(1, 2), b"abc\0abc\0def\0"+bytes(4)+b"def\0")
        storage = cb.Storage(disc, self.cfg)
        candidate = cb.placed(place(b"abc\0"), "b", SYMBOLS)
        self.assertEqual(candidate.code, words(0, CONST))
        self.assertEqual(candidate.overlays, ((CONST, b"abc\0"),))
        for i, value in enumerate((b"def\0", b"\0", b"nope", b"miss\0")):
            address, = place(value).addresses.values()
            self.assertEqual(address, CONST + 96 + i*16)

    def test_multiple_rodata_ranges_only(self):
        self.base.segments = {s.name: s for s in (seg(CONST, 8, ".rodata"),
                              seg(CONST+8, 8, ".data"), seg(CONST+16, 4, ".rodata"))}
        self.assertEqual(cb.rodata(self.base), (range(CONST, CONST+8), range(CONST+16, CONST+20)))


class Fixture(unittest.TestCase):
    @unittest.skipUnless(shutil.which("make") and sys.platform == "linux", "needs GNU make")
    def test_missing_range_assembles_when_file_times_run_ahead_of_make(self):
        build = hf.ROOT / "build"
        build.mkdir(exist_ok=True)
        root = Path(self.enterContext(tempfile.TemporaryDirectory(dir=build)))
        folder = root.relative_to(hf.ROOT)
        for tool in ("as", "objcopy"):
            path = root / f"mips-linux-gnu-{tool}"
            path.write_text("#!/bin/sh\n")
            path.chmod(0o755)
        write_text = Path.write_text

        def write_ahead(path, *args, **kwargs):
            write_text(path, *args, **kwargs)
            ahead = time.time() + 60
            os.utime(path, (ahead, ahead))

        with (patch.dict(os.environ, PATH=f"{root}:{os.environ['PATH']}"),
              patch.object(Path, "write_text", write_ahead)):
            unit_fixture.writable_assembly(folder, ".bss", bytes(4))
