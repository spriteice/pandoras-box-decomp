"""Class catalogue validation and synthetic GCC 2.95 vtables. No disc required."""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import sys
import tempfile
import tomllib
import unittest
from unittest.mock import patch

from tests.test_refmap import CODE, CONST, DATA, build, function, label, table

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import classes as cl
import refmap

BASE, CHILD, SIDE = CONST, CONST + 24, CONST + 56
ADJUST = 65536 - 8


def fixture():
    code = (function("Root__run", CODE, "jr $ra", "nop")
            + function("initialize", CODE+8, "addiu $v1, $v1, %lo(root)",
                       "move $v0, $a0", "jr $ra", "sw $v1, 4($a0)")
            + function("derive", CODE+24, "jal initialize", "daddu $s0, $a0, $zero",
                       "move $a0, $s0", "jal register", "addiu $a1, $a1, %lo(title)",
                       "addiu $t0, $t0, %lo(extra)", "sw $t0, 8($s0)",
                       "addiu $v1, $v1, %lo(child)", "sw $v1, 4($s0)",
                       "jr $ra", "daddu $v0, $s0, $zero")
            + function("destroy", CODE+68, "addiu $v1, $v1, %lo(child)",
                       "sw $v1, 4($a0)", "addiu $v1, $v1, %lo(root)",
                       "jr $ra", "sw $v1, 4($a0)")
            + function("create", CODE+88, "jal allocate", "addiu $a0, $zero, 32",
                       "jal derive", "move $a0, $v0", "jr $ra", "nop")
            + function("allocate", CODE+112, "jr $ra", "nop")
            + function("register", CODE+120, "jr $ra", "nop"))
    data = label("title", DATA, '.asciz "Child"')
    rodata = (table("root", BASE, 0, 0, 0, "Root__run", 0, 0)
              + table("child", CHILD, 0, 0, 0, "Root__run", 0, "destroy", 0, 0)
              + table("extra", SIDE, ADJUST, 0, ADJUST, "Root__run", 0, 0))
    mapping = build(code, data, rodata, const_size=80)
    instructions = {}
    list(refmap.parse("test.s", code.splitlines(), instructions=instructions))
    return mapping, instructions


class Recovery(unittest.TestCase):
    def test_calls_delay_slots_size_and_reverse_teardown(self):
        mapping, code = fixture()
        records, orphans, problems = cl.analyze(mapping, code, {"Root__run": None},
                                                {"allocate": 0}, None)
        self.assertEqual((orphans, problems), ([], []))
        self.assertEqual(list(records), [BASE, CHILD])
        child = records[CHILD]
        self.assertEqual(child["base"], BASE)
        self.assertEqual(child["base_evidence"][cl.hexaddr(BASE)], ["derive", "destroy"])
        self.assertEqual((child["size"], child["vptr_offset"]), (32, 4))
        self.assertIsNone(records[BASE]["size"])
        self.assertEqual(child["slot_count"], 2)
        self.assertFalse(child["slots"][0]["override"])
        self.assertEqual(child["symbols"], ["Root__run"])
        self.assertEqual(child["strings"][0]["text"], "Child")
        self.assertEqual(child["strings"][0]["argument"], "$a1")
        self.assertEqual(child["secondary"][0]["subobject_offset"], 8)
        self.assertEqual([(s["role"], s["order"], s["register"]) for s in child["installers"]],
                         [("constructor", 2, "$s0"), ("destructor", 1, "$a0")])

    def test_terminator_and_rejection(self):
        code = function("method", CODE, "jr $ra", "nop")
        slots = [0, 0, 0, "method", 0, 0]
        for tail, reason in (([0, 0], "without methods"), (slots[:-2], "terminator"),
                             ([ADJUST, 0, 0, "method", 0, 0], "adjustment")):
            with self.subTest(reason):
                values = slots * 2 + tail
                mapping = build(code, rodata=table("mixed", BASE, *values),
                                const_size=len(values) * 4)
                problems = []
                found = cl.tables(mapping, problems)
                self.assertEqual(list(found), [BASE, CHILD])
                self.assertEqual(found[CHILD].slots[0]["slot"], 1)
                self.assertIn(reason, problems[0])

    def test_branch_paths_stack_and_clobber(self):
        code = (function("caller", CODE, "beqz $a0, other", "nop", "b shared",
                         "addiu $v1, $v1, %lo(root)", "other:", "addiu $v1, $v1, %lo(child)",
                         "shared:", "move $t1, $v1", "jal method", "sw $t1, 16($sp)",
                         "sw $t1, 8($a0)", "jr $ra", "nop")
                + function("method", CODE+44, "jr $ra", "nop"))
        data = table("root", BASE, 0, 0, 0, "method", 0, 0)
        data += table("child", CHILD, 0, 0, 0, "method", 0, 0)
        mapping = build(code, rodata=data, const_size=48)
        instructions = {}
        list(refmap.parse("test.s", code.splitlines(), instructions=instructions))
        records, _, problems = cl.analyze(mapping, instructions, {}, {}, None)
        self.assertEqual(problems, [])
        for item in records.values():
            install, = item["installers"]
            self.assertEqual((install["role"], install["register"]), ("other", "$sp"))
            self.assertIsNone(item["vptr_offset"])
            self.assertIsNone(item["base"])

    def test_delete_bit_and_unassigned_adjusted_table(self):
        code = (function("finish", CODE, "addiu $v1, $v1, %lo(side)",
                         "andi $s0, $a1, 1", "beqz $s0, done", "sw $v1, 8($a0)",
                         "jal release", "nop", "done:", "jr $ra", "nop")
                + function("release", CODE+32, "jr $ra", "nop"))
        data = table("side", BASE, ADJUST, 0, ADJUST, "release", 0, 0)
        instructions = {}
        list(refmap.parse("test.s", code.splitlines(), instructions=instructions))
        mapping = build(code, rodata=data, const_size=24)
        records, orphans, problems = cl.analyze(mapping, instructions, {}, {}, None)
        self.assertFalse(records)
        self.assertIn("primary", problems[0])
        self.assertEqual(orphans[0]["installers"][0]["role"], "destructor")

    def test_implicit_destructor_only_installs_base(self):
        code = (function("base_finish", CODE, "addiu $v1, $v1, %lo(root)", "jr $ra",
                         "sw $v1, 4($a0)")
                + function("child_finish", CODE+12, "addiu $v1, $v1, %lo(root)",
                           "jr $ra", "sw $v1, 4($a0)"))
        data = table("root", BASE, 0, 0, 0, "base_finish", 0, 0)
        data += table("child", CHILD, 0, 0, 0, "child_finish", 0, 0)
        instructions = {}
        list(refmap.parse("test.s", code.splitlines(), instructions=instructions))
        mapping = build(code, rodata=data, const_size=48)
        records, _, problems = cl.analyze(mapping, instructions, {}, {}, None)
        self.assertIn("no observed installer", problems[0])
        self.assertEqual(records[CHILD]["base"], BASE)
        self.assertEqual(records[CHILD]["vptr_offset"], 4)
        self.assertEqual(records[CHILD]["installers"], [])
        self.assertEqual(records[BASE]["installers"][1]["role"], "destructor")

    def test_delete_likely_skips_header_adjusted_release(self):
        code = (function("finish", CODE, "andi $v0, $a1, 1", "beql $v0, $zero, done",
                         "lw $a0, 4($sp)", "jal release", "addiu $a0, $a0, -4",
                         "done:", "jr $ra", "nop")
                + function("release", CODE+28, "jr $ra", "nop"))
        instructions = {}
        list(refmap.parse("test.s", code.splitlines(), instructions=instructions))
        t = cl.trace(build(code), "finish", instructions["finish"], {})
        self.assertTrue(t.delete_test)

    def test_short_tables_unrelated_proposals_and_ancestors(self):
        known = {i: cl.Table(i, 0, [None] * i) for i in (1, 2, 3)}
        for bases, reason in (({1: {2}}, "shorter"), ({3: {1, 2}}, "conflicting"),
                              ({1: {1}}, "cycle")):
            problems = []
            self.assertFalse(cl.parents(known, bases, problems))
            self.assertIn(reason, problems[0])
        self.assertEqual(cl.parents(known, {2: {1}, 3: {1, 2}}, []), {2: 1, 3: 2})

    def test_inline_base_and_member_of_larger_allocation(self):
        known = {a: cl.Table(a, 0, []) for a in (BASE, CHILD, SIDE)}
        t = cl.Trace(stores=[cl.Store(CODE+8, BASE, "$v0", 4, CODE, 4),
                             cl.Store(CODE+12, CHILD, "$v0", 4, CODE, 4),
                             cl.Store(CODE+16, SIDE, "$s0", 4, CODE, 20)],
                     calls=[cl.Call(CODE, "alloc", [("constant", 40)])])
        bases, _, sizes, _ = cl.evidence({"factory": t}, known, {}, {"alloc": 0}, None)
        self.assertEqual(dict(bases), {CHILD: {BASE: ["factory"]}})
        self.assertEqual(list(sizes), [CHILD])
        self.assertEqual(sizes[CHILD][0]["size"], 40)

    def test_pool_request_must_reach_allocator(self):
        t = cl.Trace(calls=[cl.Call(CODE, "select", [("constant", 72)]),
                            cl.Call(CODE+8, "pop", [(CODE, 0)]),
                            cl.Call(CODE+16, "pop", [None])])
        self.assertEqual(cl.allocations(t, {}, ("select", "pop")), {CODE+8: 72})


class Catalogue(unittest.TestCase):
    def test_repository_catalogue(self):
        text = cl.CONFIG.read_text(encoding="utf-8")
        self.assertEqual(cl.render(cl.validate(tomllib.loads(text))), text)

    def test_table_symbols_name_their_class(self):
        rows = cl.validate({"class": [dict(name=cl.placeholder(BASE), vtable=BASE),
                                      dict(name="Child", vtable=CHILD, evidence="source", secondary=[SIDE])]})
        name = f"_vt$14{cl.placeholder(BASE)}"

        def problems(**symbols):
            return list(cl.check_tables(rows, {k: cl.refmap.hf.Definition(*v) for k, v in symbols.items()}))

        good = {name: (BASE, False), "_vt$5Child": (CHILD, False), "_vt$5Child$6Holder": (SIDE, False)}
        self.assertEqual(problems(other=(BASE, False), **good), [])
        for change in ({name: (CHILD, False)}, {"_vt$5Child": (SIDE, False)}, {name: (BASE, True)},
                       {"_vt$5Child$6Holder": (CHILD, False)}, {name+"$5Child": (SIDE, False)},
                       {"_vt$6Child": (CHILD, False)}, {"_vt$5Other": (CHILD, False)},
                       {"_vt$Child": (CHILD, False)}, {"_vt$5Child$1A$1B": (SIDE, False)}):
            with self.subTest(change):
                found, = problems(**change)
                self.assertIn(next(iter(change)), found)

    def test_allocation_configuration(self):
        starts = {CODE: "alloc", CODE+8: "selector", CODE+16: "pop"}
        config = dict(allocation=[dict(address=CODE, argument=0)],
                      pool=dict(selector=CODE+8, allocate=CODE+16))
        self.assertEqual(cl.allocation_calls(config, starts), ({"alloc": 0}, ("selector", "pop")))
        for change in (dict(address=DATA), dict(argument=-1), dict(argument=len(cl.ARGS))):
            with self.subTest(change), self.assertRaises(ValueError):
                cl.allocation_calls(dict(config, allocation=[config["allocation"][0] | change]), starts)

    def test_bad_entries(self):
        a = dict(name="Root", vtable=BASE, evidence="source")
        b = dict(name="Child", vtable=CHILD, evidence="source", base="Root")
        for change in (dict(vtable=BASE), dict(secondary=[BASE]), dict(secondary=[]),
                       dict(evidence=" "), dict(name="Root"), dict(name="1type"),
                       dict(name=cl.placeholder(BASE)), dict(extra=True),
                       dict(base="Child"), dict(base="Missing"), dict(vtable=True)):
            with self.subTest(change), self.assertRaises(ValueError):
                cl.validate({"class": [a, b | change]})
        with self.assertRaisesRegex(ValueError, "cycle"):
            cl.validate({"class": [a | dict(base="Child"), b]})

    def test_cli_write_check_show_and_citations(self):
        mapping, code = fixture()
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "config/classes.toml"
            path.parent.mkdir()
            (path.parent / "class_calls.toml").write_text(
                f"[[allocation]]\naddress={CODE+112}\nargument=0\n"
                f"[pool]\nselector={CODE+8}\nallocate={CODE+24}\n")
            calls = (path.parent / "class_calls.toml").read_text()

            def load(instructions):
                instructions.update(code)
                return mapping, "digest", None, {"Root__run": None}

            with (patch.object(cl, "ROOT", root), patch.object(cl, "CONFIG", path),
                  patch.object(refmap, "load", load), redirect_stdout(io.StringIO()) as log):
                self.assertEqual(cl.main(["--write"]), 0)
                rows = cl.validate(tomllib.loads(path.read_text()))
                self.assertEqual(rows[CHILD]["secondary"], [SIDE])
                rows[BASE].update(name="Root", evidence="Second-hand Root__run in config/symbol_addrs.txt")
                del rows[CHILD]
                path.write_text(cl.render(rows))
                self.assertEqual(cl.main(["--check"]), 1)
                self.assertEqual(cl.main(["--write"]), 0)
                self.assertEqual(cl.main(["--check"]), 0)
                output = root / "build/classes"
                self.assertIn("bases Root", (output / "classes.txt").read_text())
                found = json.loads((output / "classes.json").read_text())["classes"]
                self.assertEqual(found[1]["size"], 32)
                for query in ("Root", hex(SIDE)):
                    self.assertEqual(cl.main(["--show", query]), 0)
                self.assertIn("subobject +0x8", log.getvalue())
                rows = cl.validate(tomllib.loads(path.read_text()))
                proof = (f"Registered type, string {cl.hexaddr(DATA)} passed to "
                         f"{cl.hexaddr(CODE+120)} at {cl.hexaddr(CODE+36)}")
                # A registered string is a lead, never the class name itself.
                rows[CHILD].update(name="Child", evidence=proof)
                path.write_text(cl.render(rows))
                self.assertEqual(cl.main(["--check"]), 1)
                rows = cl.validate(tomllib.loads(path.read_text().replace('"Child"', '"Class_%08X"' % CHILD)
                                                 .replace(f'evidence = "{proof}"\n', "")))
                rows[CHILD]["registered"] = dict(name="Child", evidence=proof)
                path.write_text(cl.render(rows))
                # Only a call configured as registration can cite a string.
                self.assertEqual(cl.main(["--check"]), 1)
                (path.parent / "class_calls.toml").write_text(
                    calls + f"[[registration]]\naddress={CODE+120}\nargument=1\nwhy='keys the type'\n")
                self.assertEqual(cl.main(["--check"]), 0)
                self.assertIn("registered Child:", (output / "classes.txt").read_text())
                (path.parent / "class_calls.toml").write_text(
                    calls + f"[[registration]]\naddress={CODE+120}\nargument=2\nwhy='keys the type'\n")
                self.assertEqual(cl.main(["--check"]), 1)
                (path.parent / "class_calls.toml").write_text(
                    calls + f"[[registration]]\naddress={CODE+120}\nargument=1\nwhy='keys the type'\n")
                path.write_text(cl.render(rows) + "\n")
                self.assertEqual(cl.main(["--check"]), 1)
                path.write_text(cl.render(rows).replace("Root__run", "Root__other"))
                self.assertEqual(cl.main(["--check"]), 1)

    def test_second_hand_name_needs_an_owned_method(self):
        mapping, _ = fixture()
        listed = "Second-hand Root__run in config/symbol_addrs.txt"
        placed = f"Second-hand Root__run at {cl.hexaddr(CODE)}"

        def proven(name, evidence, slot, symbols):
            item = dict(installers=[], symbols=symbols, slots=[dict(function="Root__run", **slot)])
            return cl.name_proven(name, evidence, item, mapping)

        for slot, own in ((dict(override=False), False), (dict(override=True), True),
                          ({}, True)):  # the last is a slot past the base's
            with self.subTest(slot):
                self.assertEqual(proven("Root", listed, slot, ["Root__run"]), own)
                # A compiled method no longer has its second-hand name among the symbols.
                self.assertEqual(proven("Root", placed, slot, []), own)
        self.assertFalse(proven("Root", listed, {}, []))
        self.assertFalse(proven("Child", placed, {}, []))
        self.assertFalse(proven("Child", listed, {}, ["Root__run"]))
        for wrong in (placed.replace(cl.hexaddr(CODE), cl.hexaddr(CODE + 8)),
                      placed + " or so", "Root__run"):
            with self.subTest(wrong):
                self.assertFalse(proven("Root", wrong, {}, []))

    def test_registration_configuration(self):
        starts = {CODE: "register"}
        good = dict(address=CODE, argument=1, why="keys the type")
        self.assertEqual(cl.registration_calls(dict(registration=[good]), starts), {"register": 1})
        self.assertEqual(cl.registration_calls({}, starts), {})
        for change in (dict(address=DATA), dict(argument=0), dict(argument=len(cl.ARGS)),
                       dict(why=" ")):
            with self.subTest(change), self.assertRaises(ValueError):
                cl.registration_calls(dict(registration=[good | change]), starts)
        with self.assertRaises(ValueError):
            cl.registration_calls(dict(registration=[good, good]), starts)

