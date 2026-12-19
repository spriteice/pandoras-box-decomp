"""Synthetic MIPS objects and archives. No disc or toolchain required."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import sys
import tempfile
import tomllib
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tests import test_refmap as maps
from tests.elf_writer import DATA, RODATA, TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import elf32
import hash_functions
import libid
import refmap

START = 0x1000
WRITABLE = 0x18000
CONSTANT = 0x21000
GP = 0x20000
LOCAL, GLOBAL = 0, 1
FUNC, SECTION = 2, 3
ABS32, CALL, HI, LO, GPREL, LITERAL = 2, 4, 5, 6, 7, 8
LONG = "a_long_library_object.o"
MANUAL = "fixed = 0x800; // type:func\n"


def ar(*members):
    data = bytearray(b"!<arch>\n")
    for name, contents in members:
        header = f"{name:<16}{0:<12}{0:<6}{0:<6}{644:<8}{len(contents):<10}`\n"
        data.extend(header.encode() + contents)
        if len(contents) % 2:
            data.extend(b"\n")
    return bytes(data)


def jal(address):
    return 3 << 26 | address >> 2


def immediate(op, src, dest, value):
    return op << 26 | src << 21 | dest << 16 | (value & 0xffff)


def pointer(address):
    return [immediate(15, 0, 2, (address + 0x8000) >> 16), immediate(9, 2, 2, address)]


def four(n):
    return [immediate(9, i, i + 1, n + i) for i in range(4)]


def function(name, offset=0, size=0, binding=GLOBAL):
    return name, offset, size, FUNC, binding, TEXT


def candidate(member, module="libtoy", releases=("one",)):
    return dict(module=module, object=member, releases=list(releases))


def variant(*parts, align=4):
    # Leave a changed tail outside the functions under test.
    code = []
    symbols = []
    for name, body in parts:
        symbols.append(function(name, len(code)*4, len(body)*4))
        code.extend(body)
    return object_file(words(*code, *four(999)), symbols + [function("tail", len(code)*4)],
                       text_align=align)


def sample():
    # Local call, two references to the same input section, one to a named constant.
    symbols = [function("first", size=16), function("second", 16, binding=LOCAL),
               ("", 0, 0, SECTION, LOCAL, DATA), ("constant", 4, 4, 1, GLOBAL, RODATA)]
    rels = [(0, 2, CALL), (8, 3, HI), (12, 3, LO), (16, 3, HI), (20, 3, LO),
            (24, 4, HI), (28, 4, LO)]
    code = [jal(0), immediate(9, 0, 2, 11)] + pointer(4) + pointer(8) + pointer(0)
    return object_file(words(*code), symbols, rels, data=bytes(12), rodata=bytes(8),
                       extra=[(".erx.lib", 1, 2, bytes(4))])


def linked(target=START + 16, second=WRITABLE + 8):
    return ([jal(target), immediate(9, 0, 2, 11)] + pointer(WRITABLE + 4)
            + pointer(second) + pointer(CONSTANT + 4))


class Archives(unittest.TestCase):
    def test_symbol_table_long_names_and_odd_alignment(self):
        names = b"another_long_name.o/\n"
        data = ar(("/", bytes(3)), ("//", names + LONG.encode() + b"/\n"),
                  ("short.o/", b"x"), (f"/{len(names)}", b"y"))
        self.assertEqual(list(libid.members(data)), [("short.o", b"x"), (LONG, b"y")])

    def test_bad_signature_header_size_padding_and_long_offset(self):
        good = ar(("one.o/", b"x"))
        for bad in (b"", good[:20], good[:-1], good[:-2], good[:56] + b"-" + good[57:],
                    ar(("//", b"long/\n"), ("/1", b"x"))):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                list(libid.members(bad))

    def test_writer_sets_section_addresses_and_alignment(self):
        obj = elf32.Elf(object_file(words(*four(2)), executable=True, text_align=16,
                                    addresses={DATA: WRITABLE, RODATA: CONSTANT}))
        self.assertEqual(obj.section(".text").align, 16)
        self.assertEqual(obj.section(".data").address, WRITABLE)
        self.assertEqual(obj.section(".rodata").address, CONSTANT)


class Survey(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.config = self.root / "config"
        (self.config / "functions").mkdir(parents=True)
        self.symbols = self.config / "symbol_addrs.txt"
        self.symbols.write_text(MANUAL)
        self.libraries = self.config / "libraries.toml"
        self.compilers = self.config / "library_compilers.toml"
        self.own_compilers = False
        self.reports = self.root / "build/libid"
        self.folders = []
        self.image(linked() + four(77))

    def image(self, code, sizes=None, addresses=None, extra=(), entry=0):
        self.elf = elf32.Elf(object_file(
            words(*code), address=START, executable=True, entry=entry, data=bytes(32), rodata=bytes(32),
            addresses={DATA: WRITABLE, RODATA: CONSTANT, **(addresses or {})},
            extra=[*extra, (".reginfo", 1, 2, words(0, 0, 0, 0, 0, GP))]))
        a = START
        records = []
        for size in sizes or [16] * (len(code) // 4):
            records.append(hash_functions.Record(a, size, "a" * 64))
            a += size
        self.assertEqual(a, START + len(code) * 4)
        # Unless a test specifies callers, give each split an external address load.
        self.mapping = SimpleNamespace(sections={".text": range(START, a)}, symbols={},
                                       sites={}, data_sites={}, data={},
                                       access_sites={r.address-START: ("address", r.address)
                                                     for r in records})
        (self.config / "regions.toml").write_text(f"[library]\nstart={START}\nend={a}\n")
        for name, contents in hash_functions.render(records).items():
            (self.config / "functions" / name).write_bytes(contents)

    def add(self, contents, release="one", name="libtoy.a"):
        path = self.root / release / "sub" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(contents)
        spec = f"{release}={self.root / release}"
        if spec not in self.folders:
            self.folders.append(spec)

    def compiler_table(self, groups):
        rows = []
        for name, start, end, modules, compilers, flags, status in groups:
            rows.append(f"""[[group]]
name = "{name}"
text = [{start}, {end}]
modules = {modules!r}
compilers = {compilers!r}
flags = {flags!r}
status = "{status}"
evidence = "Survey cases."
""".replace("'", '"'))
        self.compilers.write_text("\n".join(rows))

    def invoke(self, *args, sdk=True, result=0):
        env = {"GOW_SDK_LIBS": os.pathsep.join(self.folders)} if sdk else {}
        if "--check" in args and not self.own_compilers and self.libraries.exists():
            # One settled group over the whole region, for tests about other rules.
            try:
                modules = sorted({c["module"] for u in self.tables().get("unit", [])
                                  for c in u.get("candidates", [])})
            except (tomllib.TOMLDecodeError, TypeError, AttributeError):
                modules = []
            region = tomllib.loads((self.config / "regions.toml").read_text())["library"]
            self.compiler_table([("all", region["start"], region["end"], modules,
                                  ["ee-gcc2.95.3-136"], ["-Os -G0"], "settled")])
        out = io.StringIO()
        with (patch.dict(os.environ, env, clear=True), redirect_stdout(out),
              patch.object(refmap, "load", return_value=(self.mapping, "", None, {})) as load,
              patch.object(hash_functions, "original_elf", return_value=(self.elf, "")) as original):
            status = libid.main(args, self.root)
        if not sdk:
            original.assert_not_called()
            load.assert_not_called()
        self.assertEqual(status, result, out.getvalue())
        return out.getvalue()

    def report(self, name="findings"):
        return (self.reports / (name + ".txt")).read_text()

    def tables(self):
        return tomllib.loads(self.libraries.read_text())

    def test_no_fallback_and_empty_check(self):
        self.assertIn("GOW_SDK_LIBS", self.invoke(sdk=False, result=1))
        self.assertIn("nothing identified", self.invoke("--check", sdk=False))
        self.folders.append("missing-folder")
        self.assertIn("RELEASE=FOLDER", self.invoke(result=1))

    def test_refuse_bad_member_in_context(self):
        self.add(ar(("broken.o/", b"x")))
        self.assertIn("libtoy.a: broken.o: truncated ELF", self.invoke(result=1))
        self.add(ar(("wrong.o/", object_file(b"", executable=True))))
        self.assertIn("libtoy.a: wrong.o: expected", self.invoke(result=1))

    def test_reference_map_preserves_sites_and_target_offsets(self):
        a, b = maps.CODE, maps.CODE + 32
        code = maps.function("caller", a, "jal method", "j method", "ori $4, $4, %lo(method)",
                             "lw $2, %gp_rel(obj)($28)", "sw $2, %lo(obj + 4)($3)",
                             "addiu $2, $2, %lo(obj + 8)", "lw $2, %lo(method)($3)", "nop")
        data = maps.table("obj", maps.DATA, 0, 0, 0, "method")
        table = maps.table("vt", maps.CONST, 0, 0, 0, b)
        mapping = maps.build(code + maps.function("method", b, "jr $ra"), data, table)
        self.assertEqual(libid.references(mapping), {
            b: {a, a+4, a+8, maps.DATA+12, maps.CONST+12},
            maps.DATA: {a+12}, maps.DATA+4: {a+16}, maps.DATA+8: {a+20}})

    def test_requires_external_reference_to_definition_not_import_or_local(self):
        self.image([jal(START+32), *four(1)[:3], *four(2), *four(3)])
        syms = [function("first"), function("inside", 16, binding=LOCAL),
                ("target", 0, 0, 0, GLOBAL, 0)]
        self.add(ar(("user.o/", object_file(words(jal(0), *four(1)[:3], *four(2)), syms,
                                             [(0, 3, CALL)])),
                    ("def.o/", object_file(words(*four(3)), [function("target")]))))
        self.mapping.access_sites = {START+16: ("address", START), 0: ("address", START+16),
                                     4: ("address", START+32)}
        self.invoke("--write")
        self.assertEqual([u["candidates"] for u in self.tables().get("unit", [])],
                         [[candidate("def.o")]])
        self.assertIn("no external reference", self.report())

    def test_static_only_requires_reference_to_function(self):
        self.image(four(2) + four(3))
        self.add(ar(("one.o/", object_file(words(*four(2)), [function("local", binding=LOCAL)])),
                    ("two.o/", object_file(words(*four(3)), [function("other", binding=LOCAL)]))))
        self.mapping.access_sites = {}
        self.mapping.data_sites = {CONSTANT: START, CONSTANT+4: START+20}
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("one.o")])

    def test_external_data_reference_and_own_pointer(self):
        self.add(sample(), name="read.o")
        self.mapping.data_sites = {WRITABLE: START}
        for offset in (0, 4):
            self.mapping.access_sites = {0: ("read", CONSTANT+offset)}
            self.invoke("--write")
            self.assertEqual("unit" in self.tables(), offset == 4)

    def test_entry_point_at_noninitial_definition_counts(self):
        self.image(four(1) + four(2), entry=START+16)
        self.mapping.access_sites = {}
        self.add(object_file(words(*four(1), *four(2)), [function("first"), function("entry", 16)]),
                 name="start.o")
        self.invoke("--write")
        self.assertIn("entry =", self.symbols.read_text())

    def test_rejected_references_propagate_across_partial_and_whole(self):
        self.image(four(1) + four(2) + four(3) + four(4), [16, 32, 16])
        self.add(ar(("one.o/", object_file(words(*four(1)), [function("first")])),
                    ("two.o/", variant(("middle", four(2) + four(3)))),
                    ("three.o/", object_file(words(*four(4)), [function("last")]))))
        self.mapping.access_sites = {START+4: ("address", START+16),
                                     START+44: ("address", START+48)}
        self.assertIn("3 unreferenced", self.invoke("--write"))
        self.assertNotIn("unit", self.tables())

    def test_reference_chain_pruned_to_a_fixed_point(self):
        count = 6
        self.image(sum((four(i) for i in range(count)), []))
        self.mapping.access_sites = {}
        for i in range(count):
            self.add(object_file(words(*four(i)), [function(f"node{i}")]), name=f"node{i}.o")
            if i:
                self.mapping.access_sites[START+16*i-4] = ("address", START+16*i)
        self.assertIn(f"{count} unreferenced", self.invoke("--write"))
        self.assertNotIn("unit", self.tables())

    def test_unreferenced_whole_does_not_block_real_partial(self):
        self.image(four(1) + four(2), [32])
        self.add(ar(("stub.o/", object_file(words(*four(2)[:2]), [function("stub")])),
                    ("real.o/", variant(("real", four(1) + four(2))))))
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("real.o")])

    def test_heavier_definition_rejects_only_disagreeing_variant(self):
        body = four(1) + four(2)
        self.image(body + [jal(START+4), *four(3)[:3]], [32, 16])
        self.add(object_file(words(*body), [function("target")]), name="heavy.o")
        for name in ("target", "different"):
            caller = object_file(words(jal(0), *four(3)[:3]),
                                 [function("stub"), (name, 0, 0, 0, GLOBAL, 0)], [(0, 2, CALL)])
            self.add(caller, name=name+".o")
        self.invoke("--write")
        heavy, light = self.tables()["unit"]
        self.assertNotIn("match", heavy)
        self.assertNotIn("match", light)
        self.assertEqual(heavy["candidates"], [candidate("heavy.o", "heavy")])
        self.assertEqual(light["candidates"], [candidate("different.o", "different")])
        self.assertIn("conflicting global target", self.report())

    def test_reference_to_discarded_variant_cannot_keep_peer(self):
        body = four(1) + four(2) + four(3)
        stub = [jal(0), *four(4)[:3], *four(5)]
        self.image(body + [jal(START+4), *stub[1:]], [48, 32])
        self.add(object_file(words(*body), [function("target")]), name="heavy.o")
        for name, offset in (("target", 0), ("different", 16)):
            caller = object_file(words(*stub), [function("stub"+name, offset),
                                                 (name, 0, 0, 0, GLOBAL, 0)], [(0, 2, CALL)])
            self.add(caller, name=name+".o")
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("heavy.o", "heavy")])
        self.assertIn("no external reference", self.report())

    def test_tied_heaviest_definitions_reject_all_bindings(self):
        self.image(four(1) + four(2) + four(3) + four(4) + four(5))
        for i, body in enumerate([four(1) + four(2), four(3) + four(4), four(5)]):
            self.add(object_file(words(*body), [function("same")]), name=f"def{i}.o")
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("conflicting global same", self.report())

    def test_short_whole_requires_consensus_at_all_offsets(self):
        self.image(four(1) + four(2))
        for name in ("one", "two"):
            same = object_file(words(*four(1)), [function("ok")])
            different = object_file(words(*four(2)), [function("common"), function(name, 8)])
            self.add(ar(("same.o/", same), ("diff.o/", different)), release=name)
        self.invoke("--write")
        self.assertEqual([u["candidates"] for u in self.tables().get("unit", [])],
                         [[candidate("same.o", releases=("one", "two"))]])
        self.assertIn("short unit names disagree", self.report())

    def test_exact_two_members_two_releases_and_gap(self):
        archive = ar(("//", LONG.encode() + b"/\n"), ("/0", sample()),
                     ("only.o/", object_file(b"", data=bytes(8))))
        for release in ("two", "one"):
            self.add(archive, release)
        out = self.invoke("--write")
        self.assertIn("2 data only", out)
        self.assertNotIn(LONG, out)
        self.assertIn("skipped section .erx.lib: 2", self.report())
        self.assertEqual(self.tables(), {
            "unit": [dict(candidates=[candidate(LONG, releases=("one", "two"))],
                          text=[START, START + 32], data=[WRITABLE, WRITABLE + 12],
                          rodata=[CONSTANT, CONSTANT + 8])],
            "unknown": [dict(start=START + 32, end=START + 48)]})
        self.assertEqual(len(self.report("units").splitlines()), 1)
        self.assertIn(f"libtoy {LONG} one,two", self.report("units"))
        self.assertIn(f"unknown {START+32:#010x}", self.report())
        rows = self.report("functions").splitlines()
        self.assertEqual([row.split()[2] for row in rows], ["exact", "exact", "unknown"])
        self.assertTrue(rows[1].endswith("second"))
        self.assertIn("second = ", self.symbols.read_text())
        self.assertNotIn(str(self.root), self.libraries.read_text())
        self.assertIn(LONG, self.invoke("--check", "--verbose"))
        self.invoke("--check", sdk=False)

    def test_check_refuses_source_calling_a_named_start_by_placeholder(self):
        self.add(ar(("toy.o/", sample())))
        self.invoke("--write")
        placeholder = f"func_{START+16:08X}"
        unrelated = f"func_{START+32:08X}"
        for folder, name in (("src", "a.cpp"), ("include/game", "a.h")):
            source = self.root / folder / name
            source.parent.mkdir(parents=True)
            source.write_text(f"int {unrelated}();\nvoid f() {{ {placeholder}(); }}\n")
            out = self.invoke("--check", sdk=False, result=1)
            self.assertIn(f"{folder}/{name} uses {placeholder}, now named second", out)
            source.write_text(f"int {unrelated}();\nvoid f() {{ second(); }}\n")
            self.invoke("--check", sdk=False)

    def test_compiler_table_covers_region_units_and_modules(self):
        # The image's library region is [START, START+48); the unit is [START, START+32).
        self.add(ar(("toy.o/", sample())))
        self.invoke("--write")
        self.own_compilers = True
        self.assertIn("missing library_compilers.toml", self.invoke("--check", sdk=False, result=1))
        sn, old = "ee-gcc2.95.3-136", "ee-gcc2.9-991111"
        good = [("toy", START, START+32, ["libtoy"], [sn], ["-O2 -G0"], "settled"),
                ("rest", START+32, START+48, [], [sn, old], ["-O2 -G0"], "tied")]
        self.compiler_table(good)
        self.assertIn("2 compiler groups", self.invoke("--check", sdk=False))
        self.assertIn("2 compiler groups", self.invoke("--check"))
        bad = {
            "gap or overlap": [good[0], ("rest", START+40, START+48, *good[1][3:])],
            "region end": [good[0], ("rest", START+32, START+40, *good[1][3:])],
            "crosses group": [("toy", START, START+16, ["libtoy"], [sn], ["-O2"], "settled"),
                              ("rest", START+16, START+48, ["libtoy"], [sn], ["-O2"], "settled")],
            "not in group": [("toy", START, START+32, ["other"], [sn], ["-O2"], "settled"), good[1]],
            "unknown compiler": [("toy", START, START+32, ["libtoy"], ["gcc-9"], ["-O2"], "settled"),
                                 good[1]],
            "status does not fit": [good[0], (*good[1][:6], "settled")],
        }
        for message, groups in bad.items():
            with self.subTest(message=message):
                self.compiler_table(groups)
                self.assertIn(message, self.invoke("--check", sdk=False, result=1))
        self.compiler_table([good[0], ("rest", START+32, START+48, [], [], [], "open")])
        self.invoke("--check", sdk=False)
        self.compiler_table([good[0], ("rest", START+32, START+48, [], [sn], ["-O2"], "tied")])
        self.assertIn("status does not fit", self.invoke("--check", sdk=False, result=1))
        # Prose in the table cites function names without protecting them.
        self.compiler_table(good)
        self.compilers.write_text(self.compilers.read_text().replace("Survey cases.", "second"))
        self.symbols.write_text(MANUAL)
        self.invoke("--write")
        self.assertIn("second =", self.symbols.read_text())

    def test_disagreeing_bases_wrong_local_call_and_out_of_range(self):
        self.add(ar(("toy.o/", sample())))
        for code, reason in [(linked(second=WRITABLE + 12), "inconsistent .data base"),
                             (linked(target=START), "inconsistent .text base"),
                             (linked(target=START + 32), "jump outside"),
                             (linked()[:-2] + pointer(WRITABLE), "outside section")]:
            with self.subTest(reason=reason):
                self.image(code)
                self.invoke("--write")
                self.assertNotIn("unit", self.tables())
                self.assertIn(reason, self.report())
                self.assertNotIn("first =", self.symbols.read_text())

    def test_gp_literal_abs32_and_no_unmasked_anchor(self):
        self.image([immediate(35, 28, 2, WRITABLE-GP), immediate(35, 28, 3, WRITABLE+4-GP),
                    CONSTANT + 4, CONSTANT])
        code = words(immediate(35, 28, 2, 0), immediate(35, 28, 3, 4), 4, 0)
        syms = [("", 0, 0, SECTION, LOCAL, DATA), ("", 0, 0, SECTION, LOCAL, RODATA)]
        rel = [(0, 1, GPREL), (4, 1, LITERAL), (8, 2, ABS32), (12, 2, ABS32)]
        self.add(object_file(code, syms + [function("init")], rel, data=bytes(8), rodata=bytes(8)), name="init.o")
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("init.o", "init")])
        self.assertEqual(unit["data"], [WRITABLE, WRITABLE + 8])
        self.assertEqual(unit["rodata"], [CONSTANT, CONSTANT + 8])

    def test_bss_small_data_and_rdata_alias(self):
        # elf_writer appends extra sections after its nine standard ones.
        first_extra = 10
        names = ("bss", "sdata", "sbss")
        bases = {first_extra+i: GP+64*i for i in range(len(names))}
        extra = [("." + name, 8 if name.endswith("bss") else 1, 3, bytes(8)) for name in names]
        indexes = range(first_extra, first_extra + 4)
        symbols = [("", 0, 0, SECTION, LOCAL, i) for i in indexes]
        rel = [(i*4, i+1, ABS32) for i in range(4)]
        obj = object_file(words(0, 0, 0, 0), symbols + [function("load")], rel,
                          extra=extra + [(".rdata", 1, 2, bytes(8))])
        self.add(obj, name="sections.o")
        self.image([*bases.values(), CONSTANT], addresses=bases, extra=extra)
        self.invoke("--write")
        unit, = self.tables()["unit"]
        for name, base in zip(names, bases.values()):
            self.assertEqual(unit[name], [base, base+8])
        self.assertEqual(unit["rodata"], [CONSTANT, CONSTANT+8])
        self.invoke("--check", sdk=False)

    def test_dry_run_only_writes_reports_and_near_comparison_masks_the_call(self):
        self.image([jal(START)] + four(2)[:3])
        obj = object_file(words(jal(0), *four(2)[:2], four(7)[2]), [function("candidate")],
                          [(0, 1, CALL)])
        self.add(obj, name="close.o")
        self.invoke()
        self.assertIn("candidate 1 differing words", self.report("functions"))
        self.assertFalse(self.libraries.exists())
        self.assertEqual(self.symbols.read_text(), MANUAL)

    def test_shared_high_checks_every_low_and_section_extent(self):
        code = pointer(0) + [pointer(4)[1], four(6)[0]]
        obj = object_file(words(*code), [("", 0, 0, SECTION, LOCAL, DATA), function("load")],
                          [(0, 1, HI), (4, 1, LO), (8, 1, LO)], data=bytes(8))
        self.add(obj, name="pair.o")
        for base, delta, reason in [(WRITABLE, 4, ""), (WRITABLE, 8, "inconsistent LO16"),
                                    (WRITABLE+28, 4, "outside section")]:
            self.image(pointer(base) + [pointer(base+delta)[1], four(6)[0]])
            self.invoke("--write")
            if reason:
                self.assertIn(reason, self.report())
                self.assertNotIn("unit", self.tables())
            else:
                self.assertEqual(self.tables()["unit"][0]["data"], [WRITABLE, WRITABLE+8])

    def test_contained_stub_becomes_unique_and_can_discard_another_stub(self):
        self.image(four(5) + four(9) + four(5))
        self.add(object_file(words(*four(5)), [function("stub")]), name="stub.o")
        self.add(object_file(words(*four(5)[2:]), [function("tiny")]), name="tiny.o")
        self.add(object_file(words(*four(5), *four(9)), [function("longer")]), name="long.o")
        self.assertIn("3 contained", self.invoke("--write"))
        self.assertEqual(self.report().count("contained"), 2)
        self.assertEqual([u["text"] for u in self.tables()["unit"]],
                         [[START, START+32], [START+32, START+48]])
        self.assertIn("longer =", self.symbols.read_text())
        self.assertIn(f"stub = 0x{START+32:08X}", self.symbols.read_text())
        self.assertNotIn("tiny =", self.symbols.read_text())

    def test_contained_global_does_not_reject_settled_definition(self):
        self.image(four(1) + four(2) + four(3))
        self.add(ar(("long.o/", object_file(words(*four(1), *four(2)), [function("longer")])),
                    ("stub.o/", object_file(words(*four(2)), [function("real")])),
                    ("real.o/", object_file(words(*four(3)), [function("real")]))))
        self.invoke("--write")
        self.assertEqual(len(self.tables()["unit"]), 2)
        self.assertIn("contained", self.report())
        self.assertNotIn("conflicting global", self.report())
        self.assertIn(f"real = 0x{START+32:08X}", self.symbols.read_text())

    def test_ambiguous_object_has_one_finding_and_leaves_unique_peer(self):
        self.image(four(5)*3)
        self.add(ar(("a.o/", object_file(words(*four(5)), [function("stub")])),
                    ("b.o/", object_file(words(*four(5)), [function("other")], text_align=64))))
        self.invoke("--write")
        self.assertEqual(self.report().count("multiple placements"), 1)
        self.assertIn("3 placements", self.report())
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("b.o")])
        self.assertIn("other =", self.symbols.read_text())

    def test_global_definition_and_rela_call_must_agree(self):
        self.add(object_file(words(*four(2)), [function("callee")]), name="callee.o")
        self.add(object_file(words(jal(0), *four(9)[:3]), [("callee", 0, 0, 0, GLOBAL, 0), function("use")],
                             rela=[(0, 1, CALL, 4)]), name="use.o")
        self.image(four(2) + [jal(START+4), *four(9)[:3]])
        self.invoke("--write")
        self.assertEqual(len(self.tables()["unit"]), 2)
        self.image(four(2) + [jal(START), *four(9)[:3]])
        self.invoke("--write")
        self.assertIn("conflicting global callee", self.report())
        self.assertNotIn("unit", self.tables())

    def test_differing_release_metadata_and_manual_names(self):
        self.image(four(4) + four(5))
        self.symbols.write_text(f"manual = 0x{START:X}; // type:func\n")
        for release in ("early", "late"):
            obj = object_file(words(*four(4), *four(5)), [function("common"), function(release, 16)])
            self.add(obj, release, name="both.o")
        self.invoke("--write")
        self.assertEqual(self.tables()["unit"][0]["candidates"],
                         [candidate("both.o", "both", ("early", "late"))])
        self.assertIn("already named manual", self.report())
        self.assertIn("release metadata differs", self.report())
        self.assertNotIn("early", self.symbols.read_text())
        self.assertNotIn("late", self.symbols.read_text())

    def test_unplaced_release_of_placed_member_still_gives_near_leads(self):
        close = four(2)
        close[-1] += 1
        self.image(four(1) + close)
        for n in (1, 2):
            self.add(object_file(words(*four(n)), [function(f"version{n}")]), str(n), name="both.o")
        self.invoke("--write")
        self.assertIn("version1 =", self.symbols.read_text())
        self.assertIn("version2 1 differing words", self.report("functions"))

    def test_prevent_dropping_a_previous_name_now_used_in_config(self):
        self.add(sample(), name="same.o")
        self.invoke("--write")
        before = self.symbols.read_bytes()
        (self.config / "classes.toml").write_text('method = "second"\n')
        self.invoke("--check")
        self.add(object_file(words(*four(4))), name="same.o")
        self.assertIn("cannot remove second", self.invoke("--write", result=1))
        self.assertEqual(self.symbols.read_bytes(), before)

    def test_bad_relocation_offsets_and_broken_delimiters(self):
        self.add(object_file(words(*four(9)), [function("bad")], [(16, 1, ABS32)]), name="offset.o")
        self.assertIn("invalid or duplicate relocation", self.invoke(result=1))
        self.add(sample(), name="offset.o")
        self.symbols.write_text(MANUAL + libid.BEGIN + "\n")
        self.assertIn("expected one ordered", self.invoke("--write", result=1))
        self.assertFalse(self.libraries.exists())

    def test_global_consistency_across_units_with_addends(self):
        for n in (3, 7):
            obj = object_file(words(jal(4), *four(n)[:3]), [("other", 0, 0, 0, GLOBAL, 0), function(f"use{n}")],
                              [(0, 1, CALL)])
            self.add(obj, name=f"caller{n}.o")
        for delta in (0, 4):
            self.image([jal(START), *four(3)[:3], jal(START+delta), *four(7)[:3]])
            self.invoke("--write")
            if delta:
                self.assertIn("conflicting global other", self.report())
                self.assertNotIn("unit", self.tables())
            else:
                self.assertEqual(len(self.tables()["unit"]), 2)

    def test_equivalent_members_merge_and_keep_consensus_name(self):
        self.add(ar(("b.o/", sample()), ("a.obj/", sample())))
        self.add(ar(("b.o/", sample())), release="two")
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["candidates"], [candidate("a.obj"), candidate("b.o", releases=("one", "two"))])
        self.assertIn("first =", self.symbols.read_text())
        self.assertIn("a.obj", self.report("units"))
        self.assertIn("b.o", self.report("functions"))
        self.invoke("--check")
        self.invoke("--check", sdk=False)

    def test_equivalent_members_omit_disputed_names_and_keep_other_offsets(self):
        self.image(four(1) + four(2))
        for name in ("right", "left"):
            self.add(object_file(words(*four(1), *four(2)), [function(name), function("same", 16)]),
                     name=name+".o")
        self.invoke("--write")
        self.assertEqual(len(self.tables()["unit"][0]["candidates"]), 2)
        self.assertRegex(self.report(), "omitted .*left.*right")
        self.assertNotIn("has no function symbol", self.report())
        self.assertIn("same =", self.symbols.read_text())
        self.assertNotIn("left =", self.symbols.read_text())
        self.assertNotIn("right =", self.symbols.read_text())

    def test_consensus_requires_name_at_offset_in_every_candidate_but_not_same_size(self):
        code = words(*four(1), *four(2))
        self.image(four(1) + four(2))
        self.add(ar(("short.o/", object_file(code, [function("both", size=12), function("extra", 16)])),
                    ("long.o/", object_file(code, [function("both", size=16)]))))
        self.invoke("--write")
        self.assertIn("both =", self.symbols.read_text())
        self.assertNotIn("extra =", self.symbols.read_text())
        self.assertRegex(self.report(), "omitted .*extra")

    def test_different_masks_on_same_range_conflict(self):
        self.image([jal(START), *four(2)[:3]])
        self.add(ar(("a.o/", object_file(words(jal(START), *four(2)[:3]), [function("raw")])),
                    ("b.o/", object_file(words(jal(0), *four(2)[:3]), [function("call")], [(0, 1, CALL)]))))
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("overlaps", self.report())

    def test_partial_overlap_conflicts(self):
        self.image(four(1) + four(2) + four(3))
        self.add(ar(("a.o/", object_file(words(*four(1), *four(2)), [function("left")])),
                    ("b.o/", object_file(words(*four(2), *four(3)), [function("right")]))))
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("conflict:", self.report())
        self.assertIn("b.o", self.report())

    def test_partial_pair_in_order_with_gap_and_changed_tail(self):
        # The two short functions occupy exactly 125% of the input text.
        middle = four(6)
        middle[1] += 1
        self.image(four(1) + middle + four(8) + four(9) + four(2))
        obj = variant(("first", four(1)), ("changed", four(6)), ("second", four(2)))
        for release in ("two", "one"):
            self.add(ar(("pair.o/", obj)), release)
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit, dict(text=[START, START+80], candidates=[
            candidate("pair.o", releases=("one", "two"))], match="partial", functions=[2, 4]))
        self.assertIn("partial 2/4", self.report("units"))
        rows = self.report("functions").splitlines()
        self.assertEqual([r.split()[2] for r in rows], ["exact", "near", "unknown", "unknown", "exact"])
        self.assertIn("partial", rows[0])
        self.assertIn("partial", rows[-1])
        self.assertNotIn("has no function symbol", self.report())
        self.assertIn("first =", self.symbols.read_text())
        self.assertIn("second =", self.symbols.read_text())
        self.assertNotIn("changed =", self.symbols.read_text())
        self.invoke("--check")
        self.invoke("--check", sdk=False)
        original = self.libraries.read_text()
        for bad in ("[0, 4]", "[5, 4]", "[true, 4]", "[2]", "[2, 4]\ndata = [4, 8]"):
            self.libraries.write_text(original.replace("[2, 4]", bad))
            self.assertIn("invalid partial unit", self.invoke("--check", sdk=False, result=1))

    def test_partial_releases_union_and_drop_only_moved_name(self):
        first, middle, last = [four(i) + four(i+1) for i in (1, 3, 5)]
        moved = four(7) + four(8)
        self.image(first + middle + last + moved + moved + four(9), [32, 32, 32, 32, 48])
        # Both versions of "moved" are unique and the longer one would win by weight.
        self.add(variant(("first", first), ("middle", middle), ("moved", moved + moved)),
                 "one", "pair.o")
        self.add(variant(("middle", middle), ("last", last), ("moved", moved + four(9))),
                 "two", "pair.o")
        self.invoke("--write")
        expected = dict(text=[START, START+96], match="partial", functions=[3, 5],
                        candidates=[candidate("pair.o", "pair", ("one", "two"))])
        self.assertEqual(self.tables().get("unit"), [expected])
        self.assertIn("moved: partial addresses disagree", self.report())
        self.assertNotIn("moved =", self.symbols.read_text())
        self.invoke("--check")

    def test_contained_partial_leaves_outer_span(self):
        first, middle, last = [four(i) + four(i+1) for i in (1, 3, 5)]
        self.image(first + middle + last, [32]*3)
        self.add(variant(("first", first), ("last", last)), name="outer.o")
        self.add(variant(("middle", middle)), name="inner.o")
        self.assertIn("1 contained", self.invoke("--write"))
        unit, = self.tables()["unit"]
        self.assertEqual(unit["text"], [START, START+96])
        self.assertEqual(unit["candidates"], [candidate("outer.o", "outer")])
        self.assertNotIn("middle =", self.symbols.read_text())

    def test_partial_high_needs_a_low_but_it_can_be_outside(self):
        fixed = four(5) + four(6)[:2]
        self.image(fixed + [pointer(WRITABLE)[0]]*2, [32])
        syms = [function("body", size=32), ("data", 0, 0, 0, GLOBAL, 0)]
        for low in ([], [(32, 2, LO)]):
            obj = object_file(words(*fixed, pointer(0)[0], *pointer(0)), syms,
                              [(24, 2, HI), (28, 2, HI), *low])
            self.add(obj, name="high.o")
            out = self.invoke("--write")
            if low:
                self.assertIn("2 unverified HI16", out)
                self.assertIn("body =", self.symbols.read_text())
            else:
                self.assertIn("unpaired HI16", self.report())
                self.assertNotIn("unit", self.tables())

    def test_short_pair_requires_order_and_bounded_span(self):
        self.add(variant(("first", four(1)), ("last", four(2))), name="pair.o")
        for code in (four(2) + four(1), four(1) + four(8)*2 + four(2)):
            self.image(code)
            self.invoke("--write")
            self.assertNotIn("unit", self.tables())

    def test_single_function_length_and_alignment_cap(self):
        for length, prefix, accepted in [(7, 2, False), (8, 1, False), (8, 2, True)]:
            body = (four(1) + four(2))[:length]
            self.image(four(0)[:prefix] + body, [prefix*4, length*4])
            self.add(variant(("alone", body), align=16), name="large.o")
            self.invoke("--write")
            if accepted:
                unit, = self.tables()["unit"]
                self.assertEqual(unit["text"], [START+8, START+40])
                self.assertEqual(unit["functions"], [1, 2])
                self.assertIn("alone =", self.symbols.read_text())
            else:
                self.assertNotIn("unit", self.tables())
                self.assertIn("alone 0 differing words", self.report("functions"))

    def test_function_must_be_unique_outside_settled_ranges(self):
        body = four(1) + four(2)
        self.image(body + four(3) + body, [32, 16, 32])
        self.add(variant(("alone", body)), name="large.o")
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.add(object_file(words(*body, *four(3)), [function("whole")]), name="whole.o")
        self.invoke("--write")
        self.assertEqual(len(self.tables()["unit"]), 2)
        self.assertIn(f"alone = 0x{START+48:08X}", self.symbols.read_text())

    def test_ambiguous_short_name_cannot_dispute_long_name(self):
        body = four(1) + four(2)
        self.image(body + four(1), [32, 16])
        self.add(variant(("alone", body)), name="large.o")
        self.add(variant(("other", four(1))), name="small.o")
        self.invoke("--write")
        self.assertIn("alone =", self.symbols.read_text())
        self.assertNotIn("partial names disagree", self.report())

    def test_ambiguous_long_name_still_blocks_function_and_near_keeps_best(self):
        body = four(1) + four(2)
        self.image(body + four(3) + body, [48, 32])
        self.add(variant(("alone", body + four(3))), name="large.o")
        self.add(variant(("other", body)), name="small.o")
        close = body + four(3)
        close[-1] += 1
        self.add(variant(("close", close)), name="early.o")
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        lines = [line for line in self.report().splitlines() if line.startswith("near ")]
        self.assertEqual(len(lines), 2)
        self.assertIn("alone one: 0 differing words", lines[0])
        self.assertRegex(self.report(), "omitted .*alone.*other")

    def test_partial_two_unique_names_same_address(self):
        body = four(1) + four(2)
        self.image(body, [32])
        for name in ("left", "right"):
            self.add(variant((name, body)), name=name+".o")
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertRegex(self.report(), "omitted .*left.*right")
        self.assertEqual(self.report().count("near "), 1)

    def test_local_function_of_placed_member_can_dispute_partial_name(self):
        body = four(1) + four(2)
        self.image(body + four(3) + body, [32, 16, 32])
        self.add(variant(("guess", body)), name="large.o")
        self.add(object_file(words(*body, *four(3)), [function("local", size=32, binding=LOCAL)]),
                 name="placed.o")
        self.invoke("--write")
        whole, = self.tables()["unit"]
        self.assertEqual(whole["text"], [START, START+48])
        self.assertRegex(self.report(), "omitted .*guess.*local")
        self.assertNotIn("guess =", self.symbols.read_text())

    def test_interleaving_partial_units_conflict(self):
        self.image(four(1) + four(2) + four(3) + four(4))
        self.add(variant(("a", four(1)), ("c", four(3))), name="one.o")
        self.add(variant(("b", four(2)), ("d", four(4))), name="two.o")
        self.invoke("--write")
        self.assertIn("overlaps", self.report())
        self.assertNotIn("unit", self.tables())

    def test_partial_span_cannot_cross_whole_unit(self):
        self.image(four(1) + four(2) + four(3))
        self.add(variant(("a", four(1)), ("c", four(3))), name="pair.o")
        self.add(object_file(words(*four(2)), [function("b")]), name="middle.o")
        self.invoke("--write")
        whole, = self.tables()["unit"]
        self.assertEqual(whole["text"], [START+16, START+32])
        # Either side alone is an equally heavy span.
        self.assertIn("pair.o: equal spans disagree", self.report())

    def test_merged_releases_keep_heaviest_span_and_drop_the_rest(self):
        first, middle, last = [four(i) + four(i+1) for i in (1, 3, 5)]
        filler = [four(i) + four(i+1) for i in (7, 9, 11)]
        self.image(first + middle + sum(filler, []) + last, [32]*6)
        self.add(variant(("first", first), ("middle", middle)), "one", "pair.o")
        self.add(variant(("middle", middle), ("last", last)), "two", "pair.o")
        self.assertIn("1 dropped functions", self.invoke("--write"))
        unit, = self.tables()["unit"]
        self.assertEqual(unit, dict(text=[START, START+64], match="partial", functions=[2, 4],
                                    candidates=[candidate("pair.o", "pair", ("one", "two"))]))
        self.assertIn("dropped pair pair.o two last at 0x10a0", self.report())
        self.assertNotIn("last =", self.symbols.read_text())
        self.invoke("--check")

    def test_partial_low_with_its_high_outside_stays_masked(self):
        body = [pointer(0)[1]] + four(5) + four(6)[:3]
        syms = [function("before", size=16), function("body", 16, 32),
                ("", 0, 0, SECTION, LOCAL, DATA)]
        self.add(object_file(words(pointer(0)[0], *four(1)[:3], *body, *four(9)), syms,
                             [(0, 3, HI), (16, 3, LO)], data=bytes(8)), name="low.o")
        self.image(four(8) + [pointer(WRITABLE+4)[1]] + body[1:], [16, 32])
        self.assertIn("1 unverified LO16", self.invoke("--write"))
        self.assertNotIn("unresolved LO16", self.report())
        unit, = self.tables()["unit"]
        self.assertEqual(unit["text"], [START+16, START+48])
        self.assertIn("body =", self.symbols.read_text())

    def test_partial_relocates_only_function_and_does_not_bind_data(self):
        # The other function moved. Only the second call targets this function.
        syms = [function("elsewhere"), function("found", 16, 32),
                ("", 0, 0, SECTION, LOCAL, TEXT), ("", 0, 0, SECTION, LOCAL, DATA)]
        body = [jal(0), jal(24)] + pointer(0) + four(8)
        rels = [(0, 4, HI), (16, 1, CALL), (20, 3, CALL), (24, 4, HI), (28, 4, LO)]
        self.add(object_file(words(*four(9), *body), syms, rels, data=bytes(16)), name="rel.o")
        for dest in (START+8, START+32):
            self.image([jal(START+80), jal(dest)] + pointer(CONSTANT) + four(8), [32])
            self.invoke("--write")
            if dest == START+8:
                unit, = self.tables()["unit"]
                self.assertNotIn("data", unit)
                self.assertIn("found =", self.symbols.read_text())
            else:
                self.assertIn("jump outside", self.report())
                self.assertNotIn("unit", self.tables())

    def test_partial_jump_into_unlabelled_text_is_not_a_sibling_call(self):
        body = four(3) + four(4)[:3]
        syms = [function("found", size=32), ("", 0, 0, SECTION, LOCAL, TEXT)]
        self.add(object_file(words(jal(32), *body, *four(5)), syms, [(0, 2, CALL)]), name="jump.o")
        self.image([jal(START+64), *body], [32])
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("jump outside", self.report())

    def test_partial_references_agree_with_settled_globals_and_each_other(self):
        def caller(n):
            return object_file(words(jal(0), *four(n), *four(n)[:3], *four(9)),
                               [function(f"call{n}", size=32), ("target", 0, 0, 0, GLOBAL, 0)],
                               [(0, 2, CALL)])

        for n in (1, 2):
            self.add(caller(n), name=f"use{n}.o")
        self.image([jal(START), *four(1), *four(1)[:3], jal(START+64), *four(2), *four(2)[:3],
                    *four(3), *four(4), *four(5)], [32, 32, 48])
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("conflicting global target", self.report())
        self.add(object_file(words(*four(3), *four(4), *four(5)), [function("target")]), name="def.o")
        self.invoke("--write")
        self.assertEqual(len(self.tables()["unit"]), 2)
        self.assertIn("target =", self.symbols.read_text())
        self.assertIn("call2 =", self.symbols.read_text())
        self.assertNotIn("call1 =", self.symbols.read_text())
        self.assertIn("conflicting global target", self.report())

    def test_partial_and_whole_compare_weights_only_after_reference_check(self):
        body = four(1) + four(2)
        self.add(variant(("target", body)), name="partial.o")
        for size, referenced in [(16, False), (16, True), (32, True)]:
            other = (four(3) + four(4))[:size//4]
            self.image(body + other, [32, size])
            self.add(object_file(words(*other), [function("target")]), name="whole.o")
            if not referenced:
                del self.mapping.access_sites[0]
            self.invoke("--write")
            if size == 32:
                self.assertNotIn("unit", self.tables())
            else:
                unit, = self.tables()["unit"]
                self.assertEqual(unit["text"][0], START if referenced else START+32)

    def test_partial_data_pairs_do_not_assume_unchanged_section_layout(self):
        code = pointer(0) + pointer(4) + four(8)
        syms = [function("read", size=32), ("", 0, 0, SECTION, LOCAL, DATA)]
        rels = [(0, 2, HI), (4, 2, LO), (8, 2, HI), (12, 2, LO)]
        self.add(object_file(words(*code, *four(9)), syms, rels, data=bytes(8)), name="read.o")
        self.image(pointer(WRITABLE) + pointer(WRITABLE+8) + four(8), [32])
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertNotIn("data", unit)
        self.assertIn("read =", self.symbols.read_text())

    def test_partial_short_partner_lost_to_conflicting_global(self):
        def use(n):
            return [jal(0), *four(n)[:3]]

        ref = ("shared", 0, 0, 0, GLOBAL, 0)
        self.add(object_file(words(*use(1), *four(2), *four(9)),
                             [ref, function("first"), function("second", 16, 16)],
                             [(0, 1, CALL)]), name="pair.o")
        self.add(object_file(words(*use(3), *four(4), *four(9)),
                             [ref, function("third", size=32)], [(0, 1, CALL)]), name="single.o")
        self.image([jal(START), *use(1)[1:], *four(2), jal(START+4), *use(3)[1:], *four(4)],
                   [16, 16, 32])
        self.invoke("--write")
        self.assertIn("conflicting global shared", self.report())
        unit, = self.tables()["unit"]
        self.assertEqual(unit["text"], [START+32, START+64])
        self.assertIn("third =", self.symbols.read_text())

    def test_padding_through_next_start_and_region_end(self):
        self.add(object_file(words(*four(1)[:3]), [function("shorter")]), name="pad.o")
        for last in ([], four(2)):
            for pad in (0, four(1)[3]):
                self.image(four(1)[:3] + [pad] + last)
                self.invoke("--write")
                self.assertEqual("extends past" in self.report(), bool(pad))
                self.assertEqual("exact" in self.report("functions"), not pad)

    def test_check_rejects_duplicate_or_unsorted_candidates_and_bad_releases(self):
        self.add(ar(("a.o/", sample()), ("b.o/", sample())))
        self.invoke("--write")
        original = self.libraries.read_text()
        for old, new in (("b.o", "a.o"), ("a.o", "z.o"), ("candidates =", "members ="),
                         ('["one"]', '["one", "one"]'), ('["one"]', '[]'), ("b.o", "bad/path")):
            self.libraries.write_text(original.replace(old, new))
            self.assertIn("candidate", self.invoke("--check", sdk=False, result=1))

    def test_unsupported_relocation_skips_object(self):
        self.add(object_file(words(*four(77)), [function("skip")], [(0, 1, 99)]), name="x.o")
        self.assertIn("1 unsupported", self.invoke("--write"))
        self.assertIn("unsupported relocation types [99]", self.report())
        self.assertNotIn("unit", self.tables())

    def test_near_zero_size_local_and_ignored_labels(self):
        diff = four(8)
        diff[0] += 1
        far = four(9)
        far[0] += 1
        far[1] += 1
        self.image(diff + far)
        obj = object_file(words(*four(8), *four(9)), [
            function("lead", binding=LOCAL), function("$skip", 4), function(".skip", 8),
            function("far", 16)])
        self.add(obj, name="lead.o")
        self.invoke("--write")
        self.assertIn("near lead lead.o lead 1 differing words (one)", self.report("functions"))
        self.assertIn("unknown - - -", self.report("functions"))
        self.assertNotIn("unit", self.tables())
        self.assertNotIn("lead", self.symbols.read_text())

    def test_alignment_and_splat_disagreements(self):
        self.image([four(3)[0]] + four(23) + four(9)[:3])
        self.mapping.access_sites[4] = ("address", START+4)
        for align in (16, 4):
            self.add(object_file(words(*four(23)), [function("middle")], text_align=align),
                     name="m.o")
            self.invoke("--write")
            if align == 16:
                self.assertNotIn("unit", self.tables())
            else:
                self.assertIn("missing splat start", self.report())
                self.assertIn("has no function symbol", self.report())
                self.assertIn(f"middle = 0x{START+4:08X}; // type:func size:0xc", self.symbols.read_text())
                self.assertIn("no recorded function start", self.invoke("--check", sdk=False, result=1))

    def test_duplicate_statics_and_config_uses_keep_placeholders(self):
        self.image(four(1) + four(2) + four(3))
        funcs = [function("helper", binding=LOCAL), function("helper", 16, binding=LOCAL),
                 function("renamed", 32)]
        self.add(object_file(words(*four(1), *four(2), *four(3)), funcs), name="x.o")
        (self.config / "classes.toml").write_text(f'method = "func_{START+32:08X}"\n')
        self.assertIn("2 duplicate names", self.invoke("--write"))
        self.assertNotIn("helper", self.symbols.read_text())
        self.assertNotIn("renamed", self.symbols.read_text())
        self.assertIn("used in classes.toml", self.report())

    def test_replace_old_block_preserves_other_lines_and_detects_drift(self):
        self.add(sample(), name="old.o")
        before, after = MANUAL.replace("\n", "\r\n"), "// untouched"
        self.symbols.write_bytes((before + libid.BEGIN + "\nold = 0x1000; // type:func\n"
                                  + libid.END + "\n" + after).encode())
        self.invoke("--write")
        result = self.symbols.read_bytes()
        self.assertTrue(result.startswith(before.encode()) and result.endswith(after.encode()))
        self.assertNotIn(b"old =", result)
        self.assertIn(b"first =", result)
        self.invoke("--write")
        self.assertEqual(result, self.symbols.read_bytes())
        self.symbols.write_bytes(result.replace(b"first =", b"stale ="))
        self.assertIn("differs", self.invoke("--check", result=1))
        self.symbols.write_bytes(result)
        self.libraries.write_text(self.libraries.read_text().replace("old.o", "new.o"))
        self.assertIn("differs", self.invoke("--check", result=1))

    def test_check_bad_units_unknown_ranges_and_symbol_starts(self):
        self.add(sample(), name="first.o")
        self.add(object_file(words(*four(77)), [function("third")]), name="last.o")
        self.invoke("--write")
        self.invoke("--check", sdk=False)
        original = self.libraries.read_text()
        for old, new, reason in [(START+32, START+16, "overlap"), (START, START+4, "no recorded"),
                                 (START+48, START+52, "outside library")]:
            prefix = "text = [" if old != START+48 else ", "
            self.libraries.write_text(original.replace(f"{prefix}{old:#010x}", f"{prefix}{new:#010x}"))
            self.assertIn(reason, self.invoke("--check", sdk=False, result=1))
        self.libraries.write_text(original + "\n[[unknown]]\nstart=1\nend=2\n")
        self.assertIn("unknown runs", self.invoke("--check", sdk=False, result=1))
        self.libraries.write_text(original)
        symbols = self.symbols.read_text()
        for target, reason in [(START+32, "outside its unit"), (START+4, "no recorded")]:
            self.symbols.write_text(symbols.replace(f"first = 0x{START:08X}", f"first = 0x{target:08X}"))
            self.assertIn(reason, self.invoke("--check", sdk=False, result=1))


if __name__ == "__main__":
    unittest.main()
