"""Synthetic split, object and executable tests for the reference map."""
from contextlib import redirect_stdout
import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tests.elf_writer import RODATA, TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import hash_functions as hf
import matches
import refmap as rm

CODE, DATA, CONST, BSS = 64, 256, 512, 768
REGIONS = {"sample": {"start": CODE, "end": DATA}}


def row(address, operation):
    return f"  /* {address:x} {address:08X} {0:08X} */  {operation}\n"


def function(name, address, *lines):
    text = f"glabel {name}\n"
    for line in lines:
        if line.endswith(":") or line.startswith(("jlabel ", "alabel ")):
            text += line + "\n"
        else:
            text += row(address, line)
            address += hf.WORD
    return text + f"endlabel {name}\n"


def label(name, address, *entries):
    return f"dlabel {name}\n" + "".join(row(address + i*hf.WORD, entry)
                                        for i, entry in enumerate(entries))


def table(name, address, *values):
    return label(name, address, *(f".word {value}" for value in values))


def record(address, size):
    return hf.Record(address, size, "0"*64)


def build(code, data="", rodata="", bss="", *, size=16, const_size=16, alignment=16,
          definitions=None, records=None, file="main.s", reverse=False):
    sections = {".text": range(CODE, DATA), ".data": range(DATA, DATA+size),
                ".rodata": range(CONST, CONST+const_size), ".bss": range(BSS, BSS+16)}
    blocks = list(rm.parse(file, code.splitlines()))
    if records is None:
        records = {b.address: record(b.address, b.end-b.address) for b in blocks}
    for section, content in zip(rm.DATA, (data, rodata, bss)):
        lines = f'.section {section}, "a"\n' + content
        blocks.extend(rm.parse(section + ".s", lines.splitlines()))
    if reverse:
        blocks.reverse()
    alignments = dict.fromkeys(sections, alignment)
    return rm.Map(blocks, sections, alignments, records, REGIONS, definitions or {})


class References(unittest.TestCase):
    def test_calls_and_jumps(self):
        code = function("alpha", CODE, "jal beta", "jal beta", "j again", "again:",
                        "jalr $t0", "jr $t1", "jr $ra", "j beta")
        m = build(code + function("beta", CODE+28, "jr $ra"))
        a, b = m.functions["alpha"], m.functions["beta"]
        self.assertEqual(a["calls"], ["beta"])
        self.assertEqual(a["tail_calls"], ["beta"])
        self.assertEqual(b["called_by"], ["alpha"])
        self.assertEqual(b["tail_called_by"], ["alpha"])
        self.assertEqual((a["indirect_calls"], a["indirect_jumps"]), (1, 1))
        self.assertEqual(m.findings[0]["kind"], "unmatched_jump")
        self.assertEqual(a["region"], "sample")
        self.assertFalse(a["decompiled"])

    def test_tail_call_into_another_function_body(self):
        code = function("alpha", CODE, "j inner", "j alpha")
        m = build(code + function("beta", CODE+8, "nop", "alabel inner", "jr $ra"))
        self.assertEqual(m.functions["alpha"]["tail_calls"], ["inner"])
        self.assertEqual(m.functions["beta"]["tail_called_by"], [])
        self.assertEqual([(f["kind"], f["symbol"]) for f in m.findings], [("call_nonstart", "alpha")])

    def test_matchings_and_call_into_a_record(self):
        code = function("alpha", CODE, "jal middle", "alabel middle", "jalr $31, $2",
                        "jr $2", "jr $31")
        m = build(code, file="matchings/unit/alpha.s")
        a = m.functions["alpha"]
        self.assertTrue(a["decompiled"])
        self.assertEqual(a["file"], "matchings/unit/alpha.s")
        self.assertEqual(a["calls"], ["middle"])
        self.assertEqual((a["indirect_calls"], a["indirect_jumps"]), (1, 1))
        self.assertEqual([f["kind"] for f in m.findings], ["call_nonstart", "unmatched_jump"])

    def test_references_and_unpaired_high(self):
        code = function("alpha", CODE, "lui $t0, %hi(obj)", "lui $t0, %hi(obj + 4)",
                        "lwu $v0, %lo(obj)($t0)", "lwu $v0, %lo(obj)($t0)",
                        "sh $a1, %lo(obj + 0x2)($t0)", "ori $a0, $v0, %lo(alpha)")
        m = build(code, table("obj", DATA, 0))
        f = m.functions["alpha"]
        self.assertEqual(f["address_taken_by"], ["alpha"])
        self.assertEqual(f["references"], [
            dict(symbol="obj", offset=0, address=rm.hexaddr(DATA), section=".data", access="read", count=2),
            dict(symbol="obj", offset=2, address=rm.hexaddr(DATA+2), section=".data", access="write", count=1),
            dict(symbol="alpha", offset=0, address=rm.hexaddr(CODE), section=".text", access="address", count=1)])
        self.assertEqual(m.data["obj"]["referenced_by"], [
            dict(function="alpha", access="read", count=2),
            dict(function="alpha", access="write", count=1)])
        self.assertEqual([f["kind"] for f in m.findings], ["unpaired_hi"])
        self.assertIn("obj + 4", m.findings[0]["detail"])

    def test_interior_external_and_alias(self):
        code = function("alpha", CODE, "addiu $4, $4, %lo(alpha + 4)",
                        "lw $2, %gp_rel(external)($28)", "lw $2, %got(alias)($28)")
        defs = {"external": hf.Definition(1, False), "alias": hf.Definition(DATA+1, False)}
        m = build(code, table("obj", DATA, 0), definitions=defs)
        self.assertEqual([f["kind"] for f in m.findings], ["inside_function", "outside_sections"])
        self.assertIn(dict(symbol="obj", offset=1, address=rm.hexaddr(DATA+1),
                           section=".data", access="read", count=1), m.functions["alpha"]["references"])

    def test_jump_table_owner_targets_and_trailing_constant(self):
        alpha = function("alpha", CODE, "addiu $2, $2, %lo(dispatch)", "jlabel here", "jr $2")
        beta = function("beta", CODE+8, "there:", "jr $31")
        data = table("dispatch", CONST, "here", "there") + table("mixed", CONST+8, "here", 0)
        m = build(alpha + beta, rodata=data)
        d = m.data["dispatch"]
        self.assertEqual((d["kind"], d["owner"], d["padding"]), ("jump_table", "alpha", 0))
        self.assertEqual(d["entries"][1], dict(address=rm.hexaddr(CODE+8), symbol="there"))
        # The zero word fills the gap up to the next 16-byte boundary.
        self.assertEqual((m.data["mixed"]["kind"], m.data["mixed"]["padding"]), ("jump_table", 4))
        self.assertEqual(m.functions["alpha"]["jump_tables"], ["dispatch"])
        self.assertEqual(m.functions["alpha"]["jump_sites"],
                         [dict(address=rm.hexaddr(CODE+4), table="dispatch")])
        self.assertEqual([f["kind"] for f in m.findings], ["table_owners", "table_target"])

    def test_jump_table_padding_stops_short_of_alignment(self):
        code = function("alpha", CODE, "jlabel here", "jr $ra")
        # Ends at a 4-byte boundary, so two zero words cannot be padding.
        short = table("short", CONST, "here", 0, 0) + table("after", CONST+12, 0)
        # A zero between code labels is data, wherever the label ends.
        middle = table("middle", CONST, "here", 0, "here", 0)
        for rodata in (short, middle):
            name = rodata.split()[1]
            with self.subTest(name):
                self.assertEqual(build(code, rodata=rodata).data[name]["kind"], "pointer_table")
        # Sixteen zero bytes before a 256-byte boundary: padding only if the
        # section's alignment exceeds 16.
        wide = table("filler", CONST, 0) + table("wide", CONST+236, "here", 0, 0, 0, 0)
        for alignment, kind in ((16, "pointer_table"), (32, "jump_table")):
            with self.subTest(alignment=alignment):
                m = build(code, rodata=wide, const_size=256, alignment=alignment)
                self.assertEqual(m.data["wide"]["kind"], kind)

    def test_unowned_and_shared_tables(self):
        use = "lw $2, %lo(shared)($3)"
        m = build(function("one", CODE, "here:", use) + function("two", CODE+4, use),
                  table("shared", DATA, "here") + table("unused", DATA+4, "here"), size=8)
        self.assertEqual({f["symbol"] for f in m.findings if f["kind"] == "table_owners"},
                         {"shared", "unused"})

    def test_vtable_slots_flags_and_constructor(self):
        code = function("ctor", CODE, "addiu $v0, $v0, %lo(methods)", "sw $v0, 0($a0)")
        data = table("methods", CONST, 0, 0, 0x2fffe, "ctor", 0, 0, 0, "ctor", 0, 0)
        m = build(code, rodata=data, const_size=40)
        d = m.data["methods"]
        self.assertEqual(d["kind"], "vtable")
        self.assertEqual(d["entries"][1], dict(slot=1, delta=-2, index=2, function="ctor"))
        self.assertIsNone(d["entries"][-1]["function"])
        self.assertTrue(d["interior_null"])
        self.assertTrue(d["adjusted"])
        self.assertEqual(d["referenced_by"], [dict(function="ctor", access="address", count=1)])
        self.assertEqual(m.functions["ctor"]["vtables"],
                         [dict(table="methods", slot=i) for i in (1, 3)])
        self.assertEqual(m.functions["ctor"]["pointed_to_by"], ["methods"])

    def test_literal_method_needs_a_function_boundary(self):
        data = table("methods", CONST, 0, 0, 0, "one", 0, CODE+8, 0, 0)
        merged = build(function("one", CODE, "jr $ra", "nop", "jr $ra", "nop"),
                       rodata=data, const_size=32)
        self.assertEqual(merged.data["methods"]["kind"], "pointer_table")
        self.assertEqual([f["kind"] for f in merged.findings], ["vtable_nonstart"])
        self.assertIn("slot 2", merged.findings[0]["detail"])
        split = build(function("one", CODE, "jr $ra", "nop") +
                      function("two", CODE+8, "jr $ra", "nop"), rodata=data, const_size=32)
        self.assertEqual(split.findings, [])
        self.assertEqual(split.data["methods"]["entries"][2]["function"], "two")

    def test_pointer_table_and_inverse(self):
        m = build(function("a", CODE, "nop"), table("list", DATA, "a", "item + 1", "a", 0),
                  table("item", CONST, 0, 0, 0, 0))
        self.assertEqual(m.data["list"]["kind"], "pointer_table")
        self.assertEqual(m.data["list"]["points_to"], ["a", "item"])
        self.assertEqual(m.data["list"]["pointers"][1]["target"], rm.hexaddr(CONST+1))
        self.assertEqual(m.data["item"]["pointed_to_by"], ["list"])
        self.assertEqual(m.functions["a"]["pointed_to_by"], ["list"])
        self.assertEqual(m.data["item"]["kind"], "data")

    def test_strings_at_individual_addresses(self):
        code = function("alpha", CODE, "addi $2, $2, %lo(single)", "ori $2, $2, %lo(many + 4)")
        data = label("many", DATA, '.asciz "a"', r'.asciz "b\n"')
        m = build(code, data, label("single", CONST, '.asciz "abc"'))
        self.assertEqual(m.data["many"]["kind"], "strings")
        self.assertEqual(m.data["single"]["kind"], "string")
        self.assertEqual(m.functions["alpha"]["strings"], [
            dict(address=rm.hexaddr(DATA+4), text="b\n"), dict(address=rm.hexaddr(CONST), text="abc")])

    def test_each_data_section_is_mapped_once(self):
        self.assertEqual(rm.DATA, (".data", ".rodata", ".bss"))

    def test_bss_sizes(self):
        bss = (f"nonmatching x, 0x4\ndlabel x\n/* {BSS:08X} */ .space 4\n"
               f"nonmatching y, 12\ndlabel y\n/* {BSS+4:08X} */ .space 12\n")
        code = function("alpha", CODE, "sq $2, %lo(y)($3)")
        m = build(code, bss=bss)
        self.assertEqual(m.data["x"]["size"], 4)
        self.assertEqual((m.data["y"]["size"], m.data["y"]["kind"]), (12, "bss"))
        self.assertEqual(m.functions["alpha"]["references"][0]["section"], ".bss")
        for bad in ("x, 0x4", ".space 4"):
            with self.assertRaisesRegex(ValueError, "size"):
                build(code, bss=bss.replace(bad, bad[:-1]+"8"))

    def test_section_padding_directives_and_opaque_binary(self):
        code = function("a", CODE, ".word 0x0 # raw") + row(CODE+4, "nop")
        data = ('dlabel opaque\n.incbin "x.bin"\nenddlabel opaque\n' +
                label("values", DATA, ".byte 1", ".short 2", ".float 3.5", ".double 4.5")
                + row(DATA+20, ".byte 0"))
        m = build(code, data, size=20)
        self.assertEqual(list(m.data), ["values"])
        self.assertEqual(m.data["values"]["size"], 20)
        self.assertEqual(m.functions["a"]["size"], 8)
        with self.assertRaisesRegex(ValueError, "invalid .rodata"):
            build(code, rodata=data)

    def test_padding_cannot_hide_code_or_cross_sections(self):
        start = DATA - hf.WORD
        records = {start: record(start, hf.WORD)}
        with self.assertRaisesRegex(ValueError, "coverage"):
            build(function("a", start, "nop", "jal a"), records=records)
        with self.assertRaisesRegex(ValueError, "range"):
            build(function("a", CODE, "nop"), table("tail", DATA, 0) + row(CONST, ".byte 0"))

    def test_bad_input_reports_location(self):
        for instruction, reason in (("mystery $2, %lo(alpha)", "mystery"),
                                    ("lw $2, %other(alpha)($3)", "other"),
                                    ("lw $2, %lo(missing)($3)", "missing")):
            with self.subTest(reason), self.assertRaisesRegex(ValueError, "main.s:2: .*"+reason):
                build(function("alpha", CODE, instruction))
        with self.assertRaisesRegex(ValueError, "main.s:2: unknown line"):
            build("glabel alpha\nunexpected line")
        with self.assertRaisesRegex(ValueError, r"\.data.s:3: .*\.bogus"):
            build(function("a", CODE, "nop"), label("bad", DATA, ".bogus 0"))

    def test_manifest_required_both_ways(self):
        code = function("a", CODE, "nop")
        with self.assertRaisesRegex(ValueError, "no record, rerun hash_functions"):
            build(code, records={})
        with self.assertRaisesRegex(ValueError, "no glabel.*rerun hash_functions"):
            build(code, records={CODE: record(CODE, 4), CODE+4: record(CODE+4, 4)})

    def test_render_and_lookup_are_stable(self):
        code = function("a", CODE, "jal b", "jr $t0") + function("b", CODE+8, "nop")
        data = table("list", DATA, "a", "b")
        first = build(code, data)
        output = rm.render(first, "hash")
        self.assertEqual(output, rm.render(build(code, data, reverse=True), "hash"))
        self.assertEqual(json.loads(output["refmap.json"])["executable"], "hash")
        self.assertIn(rm.show(first, "a"), output["functions.txt"])
        self.assertEqual(rm.show(first, hex(DATA)), rm.show(first, "list"))
        self.assertIn(rm.show(first, "list"), output["data.txt"])
        self.assertIn("unmatched_jump", output["findings.txt"])


class Command(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_verified_elf_exposes_sections_and_rejects_bad_hash(self):
        binary = object_file(words(0), address=CODE, executable=True, data=bytes(4))
        disc = self.root / "disc"
        disc.mkdir()
        (disc / "sample").write_bytes(binary)
        sha1 = hashlib.sha1(binary).hexdigest()
        expected = {"sample": dict(size=len(binary), sha1=sha1)}
        with patch.object(hf, "ROOT", self.root), patch.object(hf.extract_disc, "load_expected",
                                                              return_value=expected):
            elf, digest = hf.original_elf()
            self.assertEqual(digest, sha1)
            self.assertEqual(elf.section(".data").size, 4)
            self.assertEqual(hf.original().address, CODE)
            (disc / "sample").write_bytes(bytes(len(binary)))
            with self.assertRaisesRegex(ValueError, "SHA-1"):
                hf.original_elf()

    def test_resolved_targets_reuse_high_addend(self):
        relocs = tuple(matches.Fixup(i*4, kind, "obj", None, None)
                       for i, kind in enumerate((matches.R_MIPS_HI16, matches.R_MIPS_LO16,
                                                matches.R_MIPS_LO16)))
        fn = matches.Function(words(1, 0xfffc, 0), relocs)
        unit = SimpleNamespace(addresses={})
        targets = matches.resolved_targets(fn, CODE, unit, {"obj": hf.Definition(DATA, False)})
        self.assertEqual([(r.offset, target) for r, _, target in targets],
                         [(0, DATA+65532), (4, DATA+65532), (8, DATA+65536)])

    def test_objects_and_cli(self):
        config = self.root / "config"
        asm = self.root / "asm"
        (self.root / "src").mkdir()
        (self.root / "src/unit.cpp").touch()
        src = self.root / "build/src"
        for folder in (config, asm / "matchings/unit", src):
            folder.mkdir(parents=True)
        # Pieces and stale objects in build/src are not additional units.
        (src / "unit").mkdir(parents=True)
        (src / "unit/piece.cpp.o").write_bytes(b"not a raw compiler unit")
        (config / "regions.toml").write_text("")
        (config / "toolchain.toml").write_text("[game_compiler]\ntext_markers=[]\n")
        (asm / "matchings/unit/a.s").write_text(function("a", CODE, "jal b",
                                                          "lw $2, %lo(x + 4)($3)"))
        (asm / "more.s").write_text(function("b", CODE+8, "nop"))
        (asm / "data.s").write_text('.section .data, "wa"\n' + table("x", DATA, 1, 2))
        symbols = {"a": hf.Definition(CODE, True, 8), "b": hf.Definition(CODE+8, True, 4),
                   "x": hf.Definition(DATA, False)}
        records = {CODE: record(CODE, 8), CODE+8: record(CODE+8, 4)}
        sections = {".text": SimpleNamespace(address=CODE, size=12, align=8),
                    ".data": SimpleNamespace(address=DATA, size=8, align=16),
                    ".rodata": SimpleNamespace(address=CONST, size=0, align=16),
                    ".bss": SimpleNamespace(address=BSS, size=0, align=16)}
        elf = SimpleNamespace(section=sections.__getitem__)
        self.enterContext(patch.object(rm, "ROOT", self.root))
        self.enterContext(patch.object(hf, "CONFIG", config))
        self.enterContext(patch.object(hf, "original_elf", return_value=(elf, "hash")))
        self.enterContext(patch.object(hf, "load_manifest", return_value=records))
        layout = rm.unit_layout.Layout([])
        self.enterContext(patch.object(hf, "load_layout", return_value=(layout, {})))
        self.enterContext(patch.object(hf, "definitions", side_effect=lambda *args: {} if args else symbols))
        with redirect_stdout(io.StringIO()) as log:
            self.assertEqual(rm.main([]), 0)
            self.assertEqual(rm.main(["--show", hex(CODE)]), 0)
        self.assertIn("matchings/unit/a.s", log.getvalue())
        output = self.root / "build/refmap"
        self.assertEqual(sorted(p.name for p in output.iterdir()),
                         ["data.txt", "findings.txt", "functions.txt", "refmap.json"])
        for call, low, problems in ((0, 4, []), (1, 4, ["R_MIPS_26"]), (0, 0, ["R_MIPS_LO16"]),
                                    (1, 0, ["R_MIPS_26", "R_MIPS_LO16"])):
            obj = object_file(words(call, low), [("a", 0, 8, 2, 1, TEXT),
                                                  ("b", 0, 0, 0, 1, 0), ("x", 0, 0, 0, 1, 0)],
                              [(0, 2, matches.R_MIPS_26), (4, 3, matches.R_MIPS_LO16)])
            (src / "unit.cpp.o").write_bytes(obj)
            with self.subTest(call=call, low=low), redirect_stdout(io.StringIO()) as log:
                self.assertEqual(rm.main(["--objects"]), int(bool(problems)))
                for message in problems:
                    self.assertIn(message, log.getvalue())
                self.assertIn(f"{len(problems)} differences", log.getvalue())


class LinkSymbols(unittest.TestCase):
    def test_every_link_file_adds_names_and_conflicts_fail(self):
        with tempfile.TemporaryDirectory() as folder:
            config = Path(folder)
            for i, file in enumerate(rm.LINK_SYMBOLS):
                (config / file).write_text(f"name{i} = {i:#x};\nshared = 0x40;\n")
            symbols = {"shared": hf.Definition(0x40, False)}
            result = rm.add_link_symbols(symbols, config)
            self.assertEqual({name: s.address for name, s in result.items()},
                             {"shared": 0x40, "name0": 0, "name1": 1, "name2": 2})
            self.assertEqual(list(symbols), ["shared"])
            (config / rm.LINK_SYMBOLS[-1]).write_text("shared = 0x44;\n")
            with self.assertRaisesRegex(ValueError, "conflicting address for shared"):
                rm.add_link_symbols(symbols, config)


class UnitData(unittest.TestCase):
    def setUp(self):
        seg = rm.unit_layout.Segment
        self.layout = rm.unit_layout.Layout([seg(0, CODE, CODE+8, "cpp", "unit"),
                                              seg(8, CONST, CONST+4, ".rodata", "unit")])
        self.table = ".section .rodata\n" + table("dispatch", CONST, "here")
        code = function("sample", CODE, "lw $2, %lo(dispatch)($3)", "here:", "jr $2")
        self.matching = list(rm.parse("matchings/unit/sample.s",
                                      (self.table + ".section .text\n" + code).splitlines()))
        self.copy = list(rm.parse("data/unit.rodata.s", self.table.splitlines()))

    def test_prefer_matching_once_and_reject_conflicts(self):
        for blocks in (self.copy + self.matching, self.matching + self.copy):
            chosen = list(rm.select_data(blocks, self.layout))
            self.assertEqual(len(chosen), 2)
            self.assertTrue(all(b.file.startswith("matchings/") for b in chosen))
        with self.assertRaisesRegex(ValueError, "duplicate"):
            list(rm.select_data(self.matching + self.copy*2, self.layout))
        with self.assertRaisesRegex(ValueError, "no .rodata entry"):
            list(rm.select_data(self.matching, rm.unit_layout.Layout([])))
        wide = self.table.replace(".word here", ".double 1.0")
        blocks = rm.parse("matchings/unit/sample.s", wide.splitlines())
        with self.assertRaisesRegex(ValueError, "outside configured"):
            list(rm.select_data(blocks, self.layout))
        self.copy[0].rows[0].arg = "other"
        with self.assertRaisesRegex(ValueError, "conflicting copy"):
            list(rm.select_data(self.matching + self.copy, self.layout))

    def test_object_low_half_and_table_interior_reference(self):
        sections = {".text": range(CODE, CODE+8), ".rodata": range(CONST, CONST+4)}
        symbols = {"sample": hf.Definition(CODE, True, 8)}
        m = rm.Map(rm.select_data(self.copy + self.matching, self.layout), sections,
                   dict.fromkeys(sections, 4), {CODE: record(CODE, 8)}, REGIONS, symbols)
        self.assertEqual(m.data["dispatch"]["owner"], "sample")
        for low, word, errors in ((0, 4, []), (4, 4, ["R_MIPS_LO16"]), (0, 0, ["R_MIPS_32"])):
            binary = object_file(words(low, 1), [("sample", 0, 8, 2, 1, TEXT),
                                                  ("", 0, 0, 3, 0, RODATA), ("", 0, 0, 3, 0, TEXT)],
                                 [(0, 2, matches.R_MIPS_LO16)], rodata=words(word),
                                 rodata_rel=[(0, 3, matches.R_MIPS_32)])
            unit = matches.Unit(rm.elf32.Elf(binary), ())
            unit.bind("unit", self.layout.units["unit"])
            self.assertEqual([d.split()[1].rstrip(":") for d in m.compare(unit, symbols)], errors)
