"""Offline batch selection, assembly extraction and pinned draft tests."""
from contextlib import redirect_stderr, redirect_stdout
from dataclasses import replace
import io
from pathlib import Path
import re
import sys
import tempfile
import tomllib
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from tests.elf_writer import object_file, words
from tests.test_check_matches import CODE as BODY, FIRST, SECOND, unit
from tests.test_refmap import BSS, CODE, CONST, DATA, build, function, label, record, row, table

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import batch as b
import branch_align
import classes
import gitenv
import pins
import refmap
import setup_distro as setup
import setup_toolchain
import unit_layout

INIT, STUB = DATA - 64, DATA - 16
CUT = unit_layout.Cut("sample", range(CODE, STUB + 8), INIT, STUB, [])
LIMITS = b.Limits(12, 600, 20)
EMPTY = classes.Catalogue({}, [], [], {}, {})
RETURN = ("jr $ra", "nop")
END = function("initialise", INIT, *RETURN) + function("stub", STUB, *RETURN)


def config():
    return tomllib.loads(b.CONFIG.read_text())


def split_text(code):
    # branch_align expects splat's uppercase file offsets.
    return re.sub(r"/\* [0-9a-f]+ ", lambda m: m[0].upper(), code)


def picker(mapping, *, catalogue=EMPTY, near=(), blocked=None, limits=LIMITS, reasons=None, first=(), **kw):
    if reasons is None:
        reasons = b.validate(config()).reasons
    return b.Picker(mapping, CUT, catalogue, set(near), blocked or {}, b.Config(limits, reasons, first, **kw))


def methods(*names, address=CONST, delta=0):
    slots = [dict(function=n, slot=i, delta=delta, index=0) for i, n in enumerate(names, 1)]
    return dict(vtable=refmap.hexaddr(address), slots=slots, slot_count=len(names), delta=delta,
                installers=[], secondary=[], strings=[], symbols=[], name="Wheel")


def catalogue(item, *orphans):
    return classes.Catalogue({CONST: item}, orphans, [], {}, {})


class Blocks(unittest.TestCase):
    def test_config(self):
        cfg = b.validate(config())
        self.assertEqual(cfg.limits, LIMITS)
        self.assertEqual(set(cfg.reasons), set(b.KINDS))
        for change in (lambda c: c.update(unknown=True),
                       lambda c: c["blocked"].append(c["blocked"][0]),
                       lambda c: c["blocked"][0].update(kind="unknown"),
                       lambda c: c["blocked"][0].update(why=" "),
                       lambda c: c["blocked"][0].pop("why"),
                       lambda c: c["blocked"][0].update(issue=False),
                       lambda c: c["blocked"][0].update(extra="typo"),
                       lambda c: c["first"][0].pop("why"),
                       lambda c: c["first"][0].update(end=c["first"][0]["start"]),
                       lambda c: c["first"][0].update(extra="typo"),
                       lambda c: c.update(first=c["first"][0]),
                       lambda c: c["compiled"].append(c["compiled"][0]),
                       lambda c: c["compiled"][0].update(address="0x100000"),
                       lambda c: c["compiled"][0].pop("why"),
                       lambda c: c["limits"].update(extra=1),
                       lambda c: c["limits"]["instructions"].update(extra=2),
                       lambda c: c["limits"]["functions"].pop("why"),
                       lambda c: c["limits"]["span"].update(value=0)):
            cfg = config()
            change(cfg)
            with self.assertRaises(ValueError):
                b.validate(cfg)

    def test_detect_and_remove_each_block(self):
        code = (function("rotate", CODE, *RETURN)
                + function("vector", CODE+8, *RETURN)
                + function("control", CODE+16, *RETURN)
                + function("reserved", CODE+24, *RETURN)
                + "/* Handwritten function */\n" + function("manual", CODE+32, *RETURN)
                + function("loose", CODE+40, "addiu $sp, $sp, 8", "nop") + END)
        mapping = build(code)
        cop2, cop0, reserved = 0x4a000038, 16 << 26, 19 << 26
        text = words(0, 0, cop2, 0, cop0, 0, reserved, 0) + bytes(DATA-CODE)
        mapping.text = SimpleNamespace(address=CODE, size=DATA-CODE, data=text)
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "main.s").write_text(split_text(code))
            blocks = b.code_blocks(mapping, set(mapping.functions), Path(tmp))
        expected = dict(vector="cop2", control="assembly", reserved="assembly",
                        manual="assembly", loose="fragment", initialise="initialiser", stub="initialiser")
        p = picker(mapping, blocked=blocks)
        self.assertEqual(p.free, {"rotate"})
        for n, kind in expected.items():
            self.assertEqual(set(p.blocked[n]), {kind})
        for kind in b.KINDS:
            cfg = config()
            cfg["blocked"] = [e for e in cfg["blocked"] if e["kind"] != kind]
            reasons = b.validate(cfg).reasons
            p = picker(mapping, blocked=blocks, reasons=reasons)
            self.assertEqual(p.free, {"rotate"} | {n for n in expected if expected[n] == kind})
            self.assertEqual(set().union(*(set(g.names) for g in p.ordered())), p.free)
        b.allow_compiled(mapping, blocks, {CODE+16})
        self.assertEqual(picker(mapping, blocked=blocks).free, {"rotate", "control"})
        for stale in (CODE, CODE+4, CODE+16):  # not blocked, not a start, already lifted
            with self.assertRaisesRegex(ValueError, "not a game function blocked as assembly"):
                b.allow_compiled(mapping, blocks, {stale})

    def test_fragment_requires_no_use_and_no_final_transfer(self):
        for ops in (("break",), ("syscall",), ("teqi $a0, 1",), ("jalr $a1",),
                    ("b .Lloop", "nop"), ("jr $ra", "move $v0, $a0", "nop")):
            fn, = branch_align.parse(function("exit", CODE, *ops).splitlines())
            f = build(function("exit", CODE, *ops)).functions["exit"]
            self.assertFalse(b.fragment(f, fn.insns), ops)
        self.assertFalse(b.fragment(f, []))
        for ops in (("move", "nop"), ("nop", "nop")):
            insns = [SimpleNamespace(op=op) for op in ops]
            self.assertTrue(b.fragment(f, insns), ops)
            for use in ("called_by", "tail_called_by", "address_taken_by", "pointed_to_by", "vtables"):
                self.assertFalse(b.fragment(dict(f, **{use: ["source"]}), insns), (ops, use))

    def test_inherited_inline_override_and_later_slots(self):
        code = "".join(function(n, CODE+i*8, *RETURN)
                       for i, n in enumerate(("base", "later", "override", "make")))
        mapping = build(code + END + function("small", INIT+8, *RETURN))
        item = methods("base", "small", "override", "later")
        item["slots"][0]["override"] = False
        item["slots"][2]["override"] = True
        item["installers"] = [dict(function="make", role="constructor")]
        p = picker(mapping, catalogue=catalogue(item))
        self.assertEqual(p.classes.emits.keys(), {"override"})
        self.assertEqual(p.classes.members[item["vtable"]], {"override", "later", "small", "make"})
        self.assertIn("later", p.free)
        self.assertIn("make", p.free)

    def test_inline_virtuals_come_with_the_function_that_emits_their_table(self):
        mapping = build(function("base", CODE, *RETURN) + function("draw", CODE+8, *RETURN) + END
                        + "".join(function(n, INIT+8*i, *RETURN)
                                  for i, n in enumerate(("small", "inherited", "side"), 1)))
        item = methods("small", "inherited", "draw")
        item["slots"][1]["override"] = False
        item["secondary"] = [methods("side", address=CONST+64, delta=-8)]
        p = picker(mapping, catalogue=catalogue(item))
        self.assertEqual(p.classes.tables, {"draw": {item["vtable"]}})
        self.assertEqual(p.around("base").names, ["base", "small", "inherited", "side", "draw"])

    def test_two_tables_in_one_label_and_inline_only_emission(self):
        code = (function("make", CODE, "addiu $t0, $t0, %lo(pair)", "move $v0, $a0",
                         "jr $ra", "sw $t0, 0($a0)")
                + function("other", CODE+16, "addiu $t0, $t0, %lo(pair + 24)", *RETURN)
                + function("draw", CODE+32, *RETURN) + END + function("tiny", INIT+8, *RETURN))
        rodata = table("pair", CONST, 0, 0, 0, "tiny", 0, 0, 0, 0, 0, "draw", 0, 0)
        mapping = build(code, rodata=rodata, const_size=48)
        instructions = {}
        list(refmap.parse("main.s", code.splitlines(), instructions=instructions))
        with patch.object(classes, "allocation_calls", return_value=({}, None)), \
                patch.object(classes, "registration_calls", return_value={}):
            cat = classes.load(mapping, instructions, {}, {})
        p = picker(mapping, catalogue=cat)
        self.assertEqual(p.classes.emits.keys(), {"make", "draw"})
        self.assertIn("other", p.free)
        self.assertIn("constructor", str(p.classes.roles["make"]))

    def test_assigned_and_unassigned_secondary(self):
        code = (function("install", CODE, "addiu $t0, $t0, %lo(side + 8)", *RETURN)
                + function("draw", CODE+16, *RETURN) + END)
        mapping = build(code, rodata=table("side", CONST, 0))
        primary = methods("draw", address=CONST+32)
        side = methods("draw", delta=-8)
        primary["secondary"] = [side]
        self.assertEqual(picker(mapping, catalogue=catalogue(primary)).classes.emits.keys(), {"draw"})
        primary["secondary"] = []
        p = picker(mapping, catalogue=catalogue(primary, side))
        self.assertEqual(p.classes.emits.keys(), {"draw", "install"})

    def test_match_and_actual_nonmatching_additions_are_done(self):
        compiler = Mock()
        compiler.compile.side_effect = [(unit(), True), (unit(BODY*2, (FIRST, SECOND)), False)]
        with patch.object(b.check_matches, "sources", return_value=[Path("src/sample.cpp")]):
            near = b.near_misses(compiler, unit_layout.Layout([]), {})
        self.assertEqual(near, {"second"})
        self.assertEqual([c.args[1] for c in compiler.compile.call_args_list], ["check", "near"])
        mapping = build(function("first", CODE, *RETURN) + function("second", CODE+8, *RETURN)
                        + function("third", CODE+16, "jal second", *RETURN) + END)
        mapping.functions["first"]["decompiled"] = True
        p = picker(mapping, near=near)
        self.assertEqual(p.free, {"third"})
        self.assertFalse(next(p.ordered()).unresolved)
        self.assertEqual(p.state("second"), "near miss")
        self.assertEqual(p.state("first"), "decompiled")


class Selection(unittest.TestCase):
    def test_each_tie_and_span_including_blocked_positions(self):
        use = "lw $t0, %lo(pool)($t1)"
        for kind in ("class", "call", "data", "bss", "rodata"):
            shared = kind in ("data", "bss", "rodata")
            first = use if shared else "jal last" if kind == "call" else "nop"
            code = (function("first", CODE, first, *RETURN)
                    + function("middle", CODE+16, *RETURN)
                    + function("last", CODE+24, use if shared else "nop", *RETURN) + END)
            kw = {}
            if shared:
                addr = dict(data=DATA, bss=BSS, rodata=CONST)[kind]
                kw[kind] = ("nonmatching pool, 16\n" + label("pool", addr, ".space 16")
                            if kind == "bss" else table("pool", addr, 0))
            mapping = build(code, **kw)
            item = methods("first")
            item["installers"] = [dict(function="last", role="destructor")]
            cat = catalogue(item) if kind == "class" else EMPTY
            for span in (1, 2):
                p = picker(mapping, limits=b.Limits(4, 40, span), catalogue=cat, near={"middle"})
                self.assertEqual(p.index["first"] == p.index["last"], span == 2 and kind != "rodata", kind)

    def test_class_chains_split_at_gaps_and_local_links_require_all_users(self):
        order = list("abcdefgh")
        self.assertEqual(b.pieces(order, ["aceh"], [], 2), [list("abcde"), ["f"], ["g"], ["h"]])
        self.assertEqual(b.pieces(order, [], ["abc", "ce", "efh"], 2),
                         [list("abcde"), ["f"], ["g"], ["h"]])

    def test_order_cycles_and_limits(self):
        code = (function("driver", CODE, "jal left", *RETURN)
                + function("left", CODE+16, "j right", "nop")
                + function("right", CODE+24, "jal left", "jal leaf", *RETURN)
                + function("leaf", CODE+40, *RETURN) + END)
        mapping = build(code)
        self.assertEqual(picker(mapping).around("driver").names, ["leaf", "left", "right", "driver"])
        for limit in (b.Limits(1, 60, 8), b.Limits(10, 3, 8), b.Limits(2, 1, 8)):
            self.assertEqual(picker(mapping, limits=limit).around("driver").names, ["leaf"])

    def test_inline_chain_before_first_caller_and_counted_once(self):
        mapping = build(function("one", CODE, "jal inner", "nop")
                        + function("two", CODE+8, "j inner", "nop")
                        + function("inner", INIT+8, "jal deep", "nop")
                        + function("deep", INIT+16, *RETURN)
                        + function("unused", INIT+24, *RETURN) + END)
        group = picker(mapping).around("one")
        self.assertEqual(group.names, ["deep", "inner", "one", "two"])
        self.assertEqual(group.instructions, 8)
        for limit in (b.Limits(3, 20, 2), b.Limits(4, 6, 2)):
            self.assertEqual(picker(mapping, limits=limit).around("one").names, group.names[:3])

    def test_inline_function_comes_with_the_function_that_takes_its_address(self):
        mapping = build(function("sort", CODE, "addiu $a0, $a0, %lo(compare)", *RETURN) + END
                        + function("compare", INIT+8, "jal swap", *RETURN)
                        + function("swap", INIT+24, *RETURN))
        self.assertEqual(picker(mapping).around("sort").names, ["swap", "compare", "sort"])

    def test_inline_function_comes_with_the_function_that_uses_its_pointer_table(self):
        mapping = build(function("run", CODE, "lw $t0, %lo(steps)($t1)", *RETURN) + END
                        + function("step", INIT+8, *RETURN), rodata=table("steps", CONST, "step", 0))
        self.assertEqual(picker(mapping).around("run").names, ["step", "run"])

    def test_first_group_goes_in_above_either_limit(self):
        mapping = build(function("driver", CODE, "jal step", *RETURN)
                        + function("next", CODE+16, *RETURN)
                        + function("step", INIT+8, *RETURN) + END)
        for limit in (b.Limits(5, 2, 3), b.Limits(5, 4, 3), b.Limits(1, 20, 3)):
            group = picker(mapping, limits=limit).around("driver")
            self.assertEqual(group.names, ["step", "driver"])
            self.assertFalse(group.unresolved)

    def test_depth_first_in_address_order_then_stop_at_first_overflow(self):
        mapping = build(function("run", CODE, "jal step", *RETURN)
                        + function("next", CODE+16, *RETURN)
                        + function("step", CODE+24, *RETURN) + END)
        self.assertEqual(picker(mapping).around("run").names, ["step", "run", "next"])
        p = picker(mapping, limits=b.Limits(4, 4, 4))
        self.assertEqual(p.around("run").names, ["step"])

    def test_growth_links_then_following_and_span(self):
        use = "lw $t0, %lo(pool)($t1)"
        mapping = build(function("before", CODE, use, *RETURN)
                        + function("center", CODE+16, use, *RETURN)
                        + function("after", CODE+32, *RETURN) + END, rodata=table("pool", CONST, 0))
        p = picker(mapping, limits=b.Limits(2, 20, 1))
        self.assertEqual(p.around("center").names, ["center", "before"])
        mapping.functions["before"]["references"] = []
        p = picker(mapping, limits=b.Limits(2, 20, 1))
        self.assertEqual(p.around("center").names, ["center", "after"])
        p = picker(mapping, near={"center"}, limits=b.Limits(2, 20, 1))
        self.assertEqual(p.around("before").names, ["before"])

    def test_first_areas_then_the_rest_by_address(self):
        code = (function("early", CODE, "jal missing", "nop")
                + function("middle", CODE+8, *RETURN) + function("late", CODE+16, *RETURN)
                + function("popular", CODE+24, *RETURN)
                + function("missing", CODE+32, *RETURN)
                + function("outside", INIT+8, "jal popular", "j popular", "nop")
                + function("user", INIT+24, "jal early", "nop") + END)
        mapping = build(code)

        def order(**kw):
            p = picker(mapping, blocked={"missing": {"cop2"}}, limits=b.Limits(1, 10, 1), **kw)
            return list(p.ordered())
        groups = order()
        self.assertEqual([g.names for g in groups], [["early"], ["middle"], ["late"], ["popular"]])
        self.assertEqual(groups[0].unresolved, {"missing"})
        self.assertEqual(groups[-1].outside, {"outside"})
        areas = (range(CODE+24, CODE+32), range(CODE+8, CODE+16))
        self.assertEqual([g.start for g in order(first=areas)], ["middle", "popular", "early", "late"])
        p = picker(mapping, near={"missing"}, limits=b.Limits(1, 10, 1))
        self.assertFalse(next(p.ordered()).unresolved)

    def test_within_keeps_pieces_by_their_first_open_function(self):
        mapping = build("".join(function(n, CODE+i*8, *RETURN) for i, n in enumerate("abcd")) + END)
        p = picker(mapping, limits=b.Limits(1, 10, 1), within=range(CODE+8, CODE+24))
        self.assertEqual([g.start for g in p.ordered()], ["b", "c"])

    def test_claimed_functions_and_those_that_need_them_wait(self):
        mapping = build(function("run", CODE, "jal inner", "nop") + function("next", CODE+8, *RETURN)
                        + function("last", CODE+16, *RETURN)
                        + function("caller", CODE+24, "jal last", "nop")
                        + function("inner", INIT+8, "jal deep", "nop")
                        + function("deep", INIT+16, *RETURN) + END)
        p = picker(mapping, claimed=frozenset({CODE+16, INIT+16}))
        self.assertEqual(p.free, {"next", "caller"})
        self.assertEqual([p.state(n) for n in ("last", "deep", "inner", "run", "next")],
                         ["claimed", "claimed", "needs claimed deep", "needs claimed deep",
                          "not decompiled"])
        group = p.around("next")
        self.assertEqual(group.names, ["next", "caller"])
        self.assertEqual(group.unresolved, {"last"})
        # Merged since the claim was read.
        mapping.functions["last"]["decompiled"] = True
        self.assertEqual(picker(mapping, claimed=frozenset({CODE+16})).state("last"), "decompiled")
        with self.assertRaisesRegex(ValueError, "not the start of a game function"):
            picker(mapping, claimed=frozenset({CODE+4}))

    def test_first_open_function_places_a_piece(self):
        mapping = build(function("other", CODE, *RETURN) + function("caller", CODE+8, "jal callee", "nop")
                        + function("callee", CODE+16, *RETURN) + END)
        for near, start in (((), "other"), (("caller",), "caller")):
            p = picker(mapping, near=near, limits=b.Limits(1, 10, 1), first=(range(CODE+16, CODE+24),))
            self.assertEqual(next(p.ordered()).start, start)

    def test_cross_piece_and_inline_dependencies(self):
        code = (function("caller", CODE, "jal inner", "nop")
                + function("friend", CODE+8, *RETURN)
                + function("inner", INIT+8, "jal friend", "nop") + END)
        self.assertEqual(picker(build(code)).around("caller").names, ["friend", "inner", "caller"])


class Inputs(unittest.TestCase):
    def test_list_loads_verified_text_once_and_leaves_no_compiler_output(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        hf = refmap.hf
        for module in (b, b.check_matches, refmap):
            self.enterContext(patch.object(module, "ROOT", root))
        config_dir = root / "config"
        for d in (config_dir, root / "src", root / "asm"):
            d.mkdir()
        self.enterContext(patch.object(hf, "CONFIG", config_dir))
        (config_dir / "regions.toml").write_text("")
        (config_dir / "compiler_warnings.toml").write_text("")
        (root / "src/sample.cpp").touch()
        names = ("vector", "plain", "init", "stub")
        starts = [CODE + 8*i for i in range(len(names))]
        (root / "asm/main.s").write_text(split_text("".join(
            function(name, addr, *RETURN) for name, addr in zip(names, starts))))
        cut = unit_layout.Cut("sample", range(CODE, CODE+32), starts[2], starts[3], [])
        layout = unit_layout.Layout([], {"sample": cut})
        records = {a: record(a, 8) for a in starts}
        text = words(18 << 26, 0, 16 << 26) + bytes(20)
        cfg = replace(b.validate(config()), compiled=frozenset({starts[1]}))
        self.enterContext(patch.object(b, "validate", return_value=cfg))
        sections = {k: SimpleNamespace(address=a, size=0, align=8)
                    for k, a in zip(refmap.DATA, (DATA, CONST, BSS))}
        sections[".text"] = SimpleNamespace(address=CODE, size=len(text), data=text, align=8)
        elf = SimpleNamespace(section=sections.__getitem__)
        verify = self.enterContext(patch.object(hf, "original_elf", return_value=(elf, "digest")))
        self.enterContext(patch.object(hf, "load_manifest", return_value=records))
        self.enterContext(patch.object(hf, "load_layout", return_value=(layout, {})))
        self.enterContext(patch.object(hf, "definitions", return_value={}))
        self.enterContext(patch.object(classes, "load", return_value=EMPTY))
        self.enterContext(patch.object(setup_toolchain, "check_compiler", return_value=[]))

        def compile_source(args, **kwargs):
            output = root / args[args.index("-o")+1]
            self.assertTrue(output.is_relative_to(root / "build"))
            self.assertFalse(output.is_relative_to(root / b.check_matches.BUILD))
            output.write_bytes(object_file(BODY, [FIRST]))
            output.with_suffix(".d").write_text("sample.o: src/sample.cpp")
            return SimpleNamespace(returncode=0, stdout="")

        with patch.object(b.proc, "run", side_effect=compile_source) as run, \
                redirect_stdout(io.StringIO()) as out:
            self.assertEqual(b.main(["--list"]), 0)
        verify.assert_called_once()
        run.assert_called_once()
        self.assertFalse((root / "build").exists())
        self.assertIn("--around plain", out.getvalue())
        self.assertNotIn("vector", out.getvalue())


class Command(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(b, "ROOT", self.root))
        asm = self.root / "asm"
        asm.mkdir()
        self.use = "lw $t0, %lo(pool)($t1)"
        self.first = split_text(function("push", CODE, self.use, "nop", ".Lagain:", "jal pop",
                                         "jal locked", "jal old", "jal almost", "jal runtime",
                                         "addiu $v0, $v0, %lo(title)", *RETURN))
        self.first = self.first.replace(".Lagain:", ".align 2\n.Lagain:")
        self.first += row(CODE+40, "nop")
        self.last = function("pop", CODE+72, self.use, *RETURN)
        code = (self.first + function("locked", CODE+48, self.use, *RETURN)
                + function("old", CODE+60, *RETURN) + function("almost", CODE+68, "nop")
                + self.last + function("use", INIT+8, "jal helper", "nop")
                + function("helper", INIT+16, *RETURN) + END
                + function("runtime", STUB+8, *RETURN))
        self.pool = table("pool", DATA, 1)
        self.title = label("title", CONST, '.asciz "push"')
        (asm / "main.s").write_text(code)
        for section, text in ((".data", self.pool), (".rodata", self.title)):
            (asm / (section + ".s")).write_text(f".section {section}\n" + text)
        self.mapping = build(code, self.pool, self.title)
        self.mapping.functions["runtime"]["region"] = "library"
        self.mapping.functions["old"]["decompiled"] = True
        self.item = methods("pop")
        self.load = self.enterContext(patch.object(b, "load", side_effect=self.pick))
        self.folder = self.root / "build/batch" / f"{CODE+72:08X}"

    def pick(self, config):
        return picker(self.mapping, catalogue=catalogue(self.item), near={"almost"},
                      blocked={"locked": {"assembly"}}, limits=config.limits, reasons=config.reasons,
                      within=config.within, claimed=config.claimed)

    def command(self, *argv, status=0):
        with redirect_stdout(io.StringIO()) as out, redirect_stderr(io.StringIO()) as err:
            self.assertEqual(b.main(list(argv)), status, err.getvalue())
        return out.getvalue(), err.getvalue()

    def test_around_addresses_done_blocked_inline_and_unknown(self):
        for target, reason in (("push", ""), (hex(CODE), ""), ("old", "decompiled"),
                               ("almost", "near miss"), ("locked", "#23")):
            out, err = self.command("--around", target, "--no-draft")
            self.assertIn("2 functions", out)
            self.assertIn(reason, err)
            self.assertTrue(self.folder.exists())
            if reason:
                self.assertIn("using its position", (self.folder / "map.txt").read_text())
        self.assertIn("inline, callers: use", self.command("--around", "helper", status=1)[1])
        for target in ("missing", "runtime"):
            self.assertIn("no game function", self.command("--around", target, status=1)[1])

    def test_map_assembly_limits_and_replace(self):
        self.folder.mkdir(parents=True)
        (self.folder / "draft.cpp").touch()
        self.command("--no-draft")
        files = {f.name: f.read_text() for f in self.folder.iterdir()}
        self.assertEqual(files.keys(), {"functions.s", "map.txt"})
        text = files["map.txt"]
        for expected in ("--no-draft", "1. pop", "2. push", "asm/main.s:1", "m2c skipped",
                         "locked - blocked assembly", "#23", "old - decompiled", "almost - near miss",
                         "runtime - library", "1 unresolved callee,", "pool used by pop, push. Outside: locked",
                         "Wheel slot 1", "emits the vtable of Wheel: " + self.item["vtable"], classes.block(self.item), "Skipped inside",
                         "padded " + refmap.hexaddr(CODE+8) + " table",
                         refmap.block_text("pool", self.mapping.data["pool"]),
                         refmap.block_text("pop", self.mapping.functions["pop"])):
            self.assertIn(expected, text)
        asm = files["functions.s"]
        self.assertIn("functions.s:3", text)
        for part in (self.first, self.last, self.pool, self.title):
            self.assertIn(part, asm)
        self.assertLess(asm.index(self.last), asm.index(self.first))
        self.assertLess(asm.index(self.first), asm.index(self.title))
        self.assertLess(asm.index(self.title), asm.index(self.pool))
        self.assertNotIn("glabel locked", asm)
        self.command("--no-draft")
        self.assertEqual(files, {f.name: f.read_text() for f in self.folder.iterdir()})
        out, _ = self.command("--functions", "1", "--instructions", "4", "--no-draft")
        self.assertIn("1 function, 3 instructions", out)
        self.assertEqual(self.load.call_args.args[0].limits, b.Limits(1, 4, LIMITS.span))
        self.command("--functions", "0", status=1)

    def test_claim_line_feeds_claimed(self):
        out, _ = self.command("--no-draft")
        line = out.splitlines()[0]
        self.assertEqual(line, f"Functions: {refmap.hexaddr(CODE+72)} {refmap.hexaddr(CODE)}")
        self.assertIn(line, (self.folder / "map.txt").read_text())
        addresses = line.split()[1:]
        self.command("--claimed", addresses[0], "--no-draft")
        self.assertIn("pop - claimed", (self.root / "build/batch" / f"{CODE:08X}" / "map.txt").read_text())
        self.assertIn("no pickable batch", self.command("--claimed", *addresses, status=1)[1])

    def test_within_range(self):
        whole = hex(CODE), hex(CODE+80)
        self.assertIn("--around push", self.command("--list", "--within", *whole)[0])
        self.assertEqual(self.command("--list", "--within", hex(CODE+72), hex(CODE+80))[0], "")
        self.assertIn("empty", self.command("--within", *reversed(whole), status=1)[1])
        for argv in (["--around", "push", "--within", *whole], ["--claimed", "push"]):
            with self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
                b.main(argv)

    def test_list_does_not_write(self):
        out, _ = self.command("--list")
        self.assertIn("--around push", out)
        self.assertFalse((self.root / "build").exists())

    def test_failure_reported_in_map(self):
        draft = "output\n/* M2C_ERROR */\n"
        with patch.object(b, "draft", return_value=(draft, ["pop"])):
            out, _ = self.command()
        self.assertIn("1 m2c failure", out)
        self.assertIn("m2c failures: pop", (self.folder / "map.txt").read_text())
        self.assertIn("Check M2C_ERROR at draft.cpp:2", (self.folder / "map.txt").read_text())
        self.assertEqual((self.folder / "draft.cpp").read_text(), draft)


STAND_IN = """
from pathlib import Path
import sys
assert sys.dont_write_bytecode
assert sys.argv[1:-1] == ["-t", "mipsee-gcc-c++", "--no-cache"]
mode = Path(sys.argv[-1]).read_text()
print("/* M2C_ERROR */")
if mode in ("failure", "mixed"):
    print("Decompilation failure in function push:")
if mode == "mixed":
    print("Internal error in function pop:")
if mode == "fatal":
    sys.exit(2)
sys.exit(int(mode != "success"))
"""


class Draft(unittest.TestCase):
    def git(self, path, *args):
        return gitenv.run(["-c", "user.name=Tests", "-c", "user.email=test@example.invalid",
                           *args], path, check=True, capture_output=True, text=True).stdout.strip()

    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(redirect_stdout(io.StringIO()))
        origin = root / "origin"
        origin.mkdir()
        self.git(origin, "init", "-q")
        (origin / "m2c.py").write_text(STAND_IN)
        (origin / ".gitignore").write_text("cache\n")
        self.git(origin, "add", "m2c.py", ".gitignore")
        tree = self.git(origin, "write-tree")
        first = self.git(origin, "commit-tree", tree, "-m", "fixture")
        pin = self.git(origin, "commit-tree", tree, "-m", "pinned", "-p", first)
        self.other = self.git(origin, "commit-tree", tree, "-m", "later", "-p", pin)
        self.git(origin, "update-ref", "--no-deref", "HEAD", self.other)
        self.cfg = dict(dir=str(root / "tools"), url=str(origin), commit=pin)
        self.path = setup.m2c_path(self.cfg)
        self.file = root / "input.s"
        self.file.write_text("success")

    def step(self, check=False):
        report = pins.Report(check)
        setup.m2c(report, self.cfg)
        return report.installed, report.problems

    def test_install_pinned_depth_one_repair_and_check(self):
        self.assertEqual(self.step(True), (0, 1))
        self.assertFalse(self.path.parent.exists())
        self.assertEqual(self.step(), (1, 0))
        self.assertEqual(self.git(self.path, "rev-parse", "HEAD"), self.cfg["commit"])
        self.assertEqual(self.git(self.path, "rev-list", "--count", "HEAD"), "1")
        self.assertEqual(self.step(), (0, 0))
        for filename in ("m2c.py", "added", "cache"):
            (self.path / filename).write_text("changed")
            self.assertEqual(self.step(True), (0, 1))
            with self.assertRaisesRegex(ValueError, "changed"):
                b.draft(self.file, ["push"], self.cfg)
            self.assertEqual(self.step(), (1, 0))
            self.assertEqual(self.step(True), (0, 0))
            self.assertEqual(list(self.path.parent.iterdir()), [self.path])

    def test_wrong_head_rejected_even_with_identical_files(self):
        self.step()
        self.git(self.path, "fetch", "--depth=1", self.cfg["url"], self.other)
        self.git(self.path, "checkout", "--detach", "FETCH_HEAD")
        with self.assertRaisesRegex(ValueError, "expected HEAD"):
            b.draft(self.file, ["push"], self.cfg)
        self.assertEqual(self.step(True), (0, 1))

    def test_report_only_named_decompilation_failures(self):
        self.step()
        for mode, expected in (("success", []), ("failure", ["push"])):
            self.file.write_text(mode)
            text, failed = b.draft(self.file, ["push", "pop"], self.cfg)
            self.assertIn("Never commit", text)
            self.assertIn("M2C_ERROR", text)
            self.assertEqual(failed, expected)
        for mode in ("error", "fatal", "mixed"):
            self.file.write_text(mode)
            with self.assertRaisesRegex(ValueError, "m2c exited"):
                b.draft(self.file, ["push", "pop"], self.cfg)

    def test_real_pin_format(self):
        cfg = setup_toolchain.load()["m2c"]
        self.assertEqual(cfg.keys(), {"url", "dir", "commit"})
        self.assertTrue(cfg["url"].startswith("https://"))
        self.assertEqual(setup.m2c_path(cfg).parent, Path("/opt/m2c"))
        with self.assertRaises(ValueError):
            setup.m2c_path(dict(cfg, commit="short"))


if __name__ == "__main__":
    unittest.main()
