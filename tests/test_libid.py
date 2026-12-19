"""Synthetic MIPS objects and archives. No disc or toolchain required."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import sys
import tempfile
import tomllib
import unittest
from unittest.mock import patch

from tests.elf_writer import DATA, RODATA, TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import elf32
import hash_functions
import libid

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
        self.reports = self.root / "build/libid"
        self.folders = []
        self.image(linked() + four(77))

    def image(self, code, sizes=None, addresses=None, extra=()):
        self.elf = elf32.Elf(object_file(
            words(*code), address=START, executable=True, data=bytes(32), rodata=bytes(32),
            addresses={DATA: WRITABLE, RODATA: CONSTANT, **(addresses or {})},
            extra=[*extra, (".reginfo", 1, 2, words(0, 0, 0, 0, 0, GP))]))
        a = START
        records = []
        for size in sizes or [16] * (len(code) // 4):
            records.append(hash_functions.Record(a, size, "a" * 64))
            a += size
        self.assertEqual(a, START + len(code) * 4)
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

    def invoke(self, *args, sdk=True, result=0):
        env = {"GOW_SDK_LIBS": os.pathsep.join(self.folders)} if sdk else {}
        out = io.StringIO()
        with patch.dict(os.environ, env, clear=True), redirect_stdout(out), patch.object(
                hash_functions, "original_elf", return_value=(self.elf, "")) as original:
            status = libid.main(args, self.root)
        if not sdk:
            original.assert_not_called()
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
            "unit": [dict(module="libtoy", object=LONG, releases=["one", "two"],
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
        self.add(object_file(code, syms, rel, data=bytes(8), rodata=bytes(8)), name="init.o")
        self.invoke("--write")
        unit, = self.tables()["unit"]
        self.assertEqual(unit["module"], "init")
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
        obj = object_file(words(0, 0, 0, 0), symbols, rel,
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
        obj = object_file(words(*code), [("", 0, 0, SECTION, LOCAL, DATA)],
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

    def test_repeated_stub_does_not_hide_longer_unique_object(self):
        self.image(four(5) + four(9) + four(5))
        self.add(object_file(words(*four(5)), [function("stub")]), name="stub.o")
        self.add(object_file(words(*four(5), *four(9)), [function("longer")]), name="long.o")
        self.invoke("--write")
        self.assertIn("multiple placements", self.report())
        unit, = self.tables()["unit"]
        self.assertEqual(unit["module"], "long")
        self.assertNotIn("stub", self.symbols.read_text())

    def test_global_definition_and_rela_call_must_agree(self):
        self.add(object_file(words(*four(2)), [function("callee")]), name="callee.o")
        self.add(object_file(words(jal(0), *four(9)[:3]), [("callee", 0, 0, 0, GLOBAL, 0)],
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
        self.assertEqual(self.tables()["unit"][0]["releases"], ["early", "late"])
        self.assertIn("already named manual", self.report())
        self.assertIn("release metadata differs", self.report())
        self.assertNotIn("early", self.symbols.read_text())
        self.assertNotIn("late", self.symbols.read_text())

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
            obj = object_file(words(jal(4), *four(n)[:3]), [("other", 0, 0, 0, GLOBAL, 0)],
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

    def test_different_members_conflict(self):
        self.add(ar(("a.o/", sample()), ("b.o/", sample())))
        self.invoke("--write")
        self.assertNotIn("unit", self.tables())
        self.assertIn("conflict:", self.report())
        self.assertIn("b.o", self.report())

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
