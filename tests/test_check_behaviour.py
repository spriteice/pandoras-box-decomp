"""Hand-written dump fragments and encoded EE functions. No compiler or disc."""
from contextlib import redirect_stdout
from dataclasses import replace
import io
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from tests.elf_writer import object_file, words
from tests.test_r5900 import immediate, jump, mmi, special

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import behaviour as b
import behaviour_rtl as rtl
import check_behaviour as cb
import check_matches as cm
import elf32
import hash_functions as hf

BASE, STACK, DEVICE = 0x1000, 0x7000, 0x5000
CFG = b.Config(STACK, range(0x2000, 0x4000), 0x8000, (range(DEVICE, DEVICE + 16),), 4, 64, 64)
JR = special(8, 31, 0, 0)
CALL = jump(3, 0x6000)
BREAK, SYSCALL = 13, 12
SP, RA = b.SP, b.RA


def add(rt, value, rs=0):
    return immediate(9, value, rs, rt)


def load(rt, offset, rs=0):
    return immediate(35, offset, rs, rt)


def store(rt, offset, rs=0):
    return immediate(43, offset, rs, rt)


def image(*instructions):
    return b.Image(BASE, words(*instructions))


def compare(left, right, *, calls=(), result="SI", cfg=CFG, **kwargs):
    return b.check(left, right, b.Interface(calls, result), b.Snapshot(), cfg, **kwargs)


def calling(slot=0, before=(), after=(), size=32):
    return image(add(SP, -size, SP), immediate(63, size - 8, SP, RA), *before, CALL, slot,
                 *after, immediate(55, size - 8, SP, RA), JR, add(SP, size, SP))


DUMP = """;; Function int first(int)
(insn (sequence[
 (call_insn:TI 2 1 3 (parallel[
    (set (reg:SF 32 $f0)
      (call (mem:SI (symbol_ref:SI ("callee()")) 0) (const_int 16 [0x10])))
    (clobber (reg:SI 31 ra)) ])
    (expr_list:REG_DEAD (reg:SI 6 a2) (nil))
    (expr_list (use (reg:TI 4 a0))
      (expr_list (use (reg:SF 44 $f12)) (nil))))
 (insn (nil)) ]))
(call_insn (call (mem:SI (reg:SI 2 v0) 0) (const_int 0)) (nil))
(insn (use (reg/i:HI 2 v0)))
(insn (use (reg/i:HI 2 v0)))
;; Function void second()
(insn (use (const_int 0 [0x0])))
(jump_insn (use (reg:SI 31 ra)) (return))
"""


class Rtl(unittest.TestCase):
    def test_text_order_uses_only_stack_and_results(self):
        info = rtl.read(DUMP, ["z", "a"])
        self.assertEqual(info["z"].calls, (b.Call(((4, "TI"), (44, "SF")), 16, "SF"), b.Call()))
        self.assertEqual(info["z"].result, "HI")
        self.assertIsNone(info["a"].result)
        self.assertEqual(info["a"].calls, ())

    def test_fail_closed_with_line(self):
        for old, new in [("reg:TI", "reg:DF"), ("reg:SF 44", "reg:SF 2"),
                         ("reg/i:HI", "reg/i:BLK"), ("const_int 16", "reg:SI 16"),
                         ("(use (reg:TI", "(use (mem:TI"), ("(set", "(set_unknown"),
                         ("(expr_list (use", "(expr_list (clobber"), ("(return)", "(return"),
                         ("(use (reg/i:HI 2 v0))", "(use (subreg:SI (reg/i:HI 2 v0) 0))"),
                         ("[0x10]", "[0x20]")]:
            with self.subTest(new=new), self.assertRaisesRegex(ValueError, "dump line"):
                rtl.read(DUMP.replace(old, new), ["x", "y"])
        with self.assertRaisesRegex(ValueError, "sections"):
            rtl.read(DUMP, ["x"])
        with self.assertRaisesRegex(ValueError, "dump line .*linking"):
            compare(image(JR, 0), calling())


class Events(unittest.TestCase):
    def test_ignored_junk_and_used_delay_slot_argument(self):
        left, right = calling(add(4, 1)), calling(add(4, 2))
        self.assertEqual(compare(left, right, calls=(b.Call(),)).status, "same")
        for mode in ("QI", "HI", "SI", "DI", "TI"):
            v = compare(left, right, calls=(b.Call(((4, mode),)),))
            self.assertEqual(v.status, "differs: call")
            high = b.digest(b.digest(0, 0), "gpr", -1, 4) & b.ee.UPPER if mode == "TI" else 0
            self.assertIn(f"event 0 call $a0 {high+1:#x} vs {high+2:#x}", v.detail)

    def test_dynamic_pairing_recursive_and_indirect(self):
        left = image(add(16, BASE), special(9, 16, 0, RA), add(4, 1), BREAK)
        right = image(jump(3, BASE), add(4, 1), BREAK)
        self.assertEqual(compare(left, right, calls=(b.Call(((4, "SI"),)),)).status, "same")
        target = image(jump(2, DEVICE), 0)
        self.assertEqual(compare(target, image(jump(2, DEVICE + 4), 0)).status, "differs: tail")

    def test_conditional_link_even_when_target_is_fallthrough(self):
        # bgezal zero is taken. bltzal zero updates ra but does not call.
        spec = b.Call(((4, "SI"),))
        for rt, expected in ((17, "differs: call"), (16, "same")):
            branch = immediate(1, 1, 0, rt)
            a = image(branch, add(4, 1), BREAK)
            c = image(branch, add(4, 2), BREAK)
            self.assertEqual(compare(a, c, calls=(spec,)).status, expected)

    def test_call_slot_io_then_call_and_stack_by_byte(self):
        left = calling(load(4, DEVICE), before=(add(5, 1), store(5, 0, SP)))
        right = calling(load(4, DEVICE), before=(add(5, 257), store(5, 0, SP)))
        v = compare(left, right, calls=(b.Call(((4, "SI"),), 4),))
        self.assertIn("event 1 call stack+0x1 0x0 vs 0x1", v.detail)

    def test_stub_clobbers_volatile_preserves_saved(self):
        left = calling(before=(add(8, 1),), after=(add(2, 0, 8),))
        right = calling(before=(add(8, 2),), after=(add(2, 0, 8),))
        self.assertEqual(compare(left, right, calls=(b.Call(),)).status, "same")
        for reg in b.SAVED:
            v = compare(image(JR, 0), image(JR, add(reg, 7)))
            self.assertIn("$" + b.NAMES[reg], v.detail)
        mtc1 = special(0, 4, 0, 20) | 17 << 26
        self.assertIn("$f20", compare(image(JR, 0), image(JR, mtc1)).detail)

    def test_mode_width_and_fpu_result(self):
        full = image(JR, mmi(0x29, 0x12, 4, 0, 2))
        low = image(JR, special(0x2d, 4, 0, 2))
        self.assertEqual(compare(full, low, result="DI").status, "same")
        self.assertIn("$v0", compare(full, low, result="TI").detail)
        mtc1 = special(0, 4, 0, 0) | 17 << 26
        self.assertIn("$f0", compare(image(JR, 0), image(JR, mtc1), result="SF").detail)
        self.assertEqual(compare(image(JR, 0), image(JR, mtc1), result=None).status, "same")

    def test_frame_local_token_zero_slots_and_stack_arguments(self):
        left = calling(add(4, 8, SP), after=(load(2, 4, SP),))
        right = calling(add(4, 16, SP), after=(load(2, 32, SP),), size=64)
        spec = b.Call(((4, "SI"),), 8)
        self.assertEqual(compare(left, right, calls=(spec,)).status, "same")
        right = calling(add(4, 16, SP), before=(add(5, 1), store(5, 4, SP)), size=64)
        self.assertIn("stack+0x4", compare(left, right, calls=(spec,)).detail)
        self.assertIn("$a0", compare(left, calling(add(4, 32, SP)), calls=(spec,)).detail)
        # Restore sp in the return slot. The low-water mark still hides the store.
        self.assertEqual(compare(image(add(SP, -16, SP), store(4, 0, SP), JR, add(SP, 16, SP)),
                                 image(JR, 0)).status, "same")

    def test_access_sets_width_order_and_state(self):
        a, b1 = load(4, 0), load(5, 4)
        self.assertEqual(compare(image(a, b1, JR, 0), image(b1, a, JR, 0)).status, "same")
        self.assertIn("only original", compare(image(a, JR, 0), image(JR, 0)).detail)
        self.assertIn("0x0/2", compare(image(a, JR, 0), image(immediate(33, 0, 0, 4), JR, 0)).detail)
        left = image(add(4, 1), JR, store(4, 4))
        right = image(add(4, 2), JR, store(4, 4))
        self.assertIn("byte 0x4 0x1 vs 0x2", compare(left, right).detail)
        self.assertIn("only candidate", compare(image(JR, 0), image(JR, store(0, 0))).detail)
        self.assertIn("event 0 call read", compare(calling(before=(a,)), calling(after=(a,)),
                                                  calls=(b.Call(),)).detail)

    def test_private_rodata_values_still_flow(self):
        left = replace(image(JR, load(2, 0)), overlays=((0, words(7)),), rodata=(range(4),))
        right = replace(image(JR, load(2, 8)), overlays=((8, words(7)),), rodata=(range(8, 12),))
        self.assertEqual(compare(left, right).status, "same")
        changed = replace(right, overlays=((8, words(8)),))
        self.assertIn("$v0", compare(left, changed).detail)
        self.assertIn("write", compare(left, replace(left, code=words(store(0, 0), JR, load(2, 0))),
                                       result=None).detail)

    def test_syscall_io_trap_and_pending_branch(self):
        left = image(add(3, 1), JR, SYSCALL)
        self.assertEqual(compare(left, left).status, "same")
        self.assertIn("syscall $v1", compare(left, image(add(3, 2), JR, SYSCALL)).detail)
        self.assertIn("code", compare(image(BREAK), image(BREAK | 1 << 6)).detail)
        self.assertIn("kind", compare(image(BREAK), image(special(52, 0, 0, 0))).detail)
        io1, io2 = load(4, DEVICE), load(5, DEVICE + 4)
        self.assertEqual(compare(image(io1, io2, JR, 0), image(io2, io1, JR, 0)).status, "differs: io")
        self.assertIn("value", compare(image(add(4, 1), JR, store(4, DEVICE)),
                                       image(add(4, 2), JR, store(4, DEVICE))).detail)
        self.assertIn("event 1", compare(image(io1, JR, add(2, 1)), image(io1, JR, add(2, 2))).detail)

    def test_dropped_abnormal_and_static_unsupported(self):
        normal = image(JR, 0)
        for bad in (image(load(2, 1), JR, 0), image(jump(2, BASE), 0)):
            self.assertEqual(compare(normal, bad).status, "differs: abnormal")
            v = compare(bad, bad)
            self.assertEqual((v.status, v.compared, v.coverage[0][0]), ("never ran", 0, 0))
        for op, kind in ((16, "COP0"), (18, "VU0"), (19, "reserved")):
            for left, right in ((image(JR, 0, op << 26), normal), (normal, image(JR, 0, op << 26))):
                v = compare(left, right)
                self.assertEqual((v.inputs, v.status), (0, "unsupported"))
                self.assertIn(kind, v.detail)


class Inputs(unittest.TestCase):
    def test_padding_only_after_transfer_and_untargeted(self):
        code = image(JR, 0, 0, add(2, 4), JR, 0, 0)
        self.assertEqual(b.required(code.decode()), {BASE + i for i in (0, 4, 12, 16, 20)})
        self.assertIn("+0xc", compare(code, code).detail)
        targeted = image(immediate(4, 3, 4, 5), 0, JR, 0, 0, JR, 0)
        self.assertIn(BASE + 16, b.required(targeted.decode()))
        self.assertIn(BASE + 8, b.required(image(CALL, 0, 0).decode()))
        self.assertNotIn(BASE + 4, b.required(image(BREAK, 0).decode()))
        self.assertIn(BASE + 12, b.required(image(JR, 0, 0, 0, add(2, 1)).decode()))
        self.assertIn(BASE + 8, b.required(image(add(4, 0), 0, 0).decode()))

    def test_unreachable_division_trap(self):
        def guarded(least=5, trap=0x1cd, guard=immediate(20, 1, 5, 0), flag=6, late=False):
            divide = special(27, 4, 5, 0)
            divided = (guard, trap, divide) if late else (divide, guard, trap)
            return image(immediate(11, least, 5, flag), immediate(5, 5, flag, 0), add(2, 0),
                         *divided, special(16, 0, 0, 2), JR, 0)

        same = compare(guarded(), guarded(flag=3))
        self.assertEqual((same.status, same.inputs), ("same", CFG.maximum), same.summary())
        self.assertIn("division traps never ran original +0x14 candidate +0x14", same.detail)
        self.assertEqual(same.coverage, ((8, 9), (8, 9)))
        late = compare(guarded(late=True), guarded(flag=3))
        self.assertEqual(late.status, "same", late.summary())
        self.assertIn("original +0x10 candidate +0x14", late.detail)
        # Zero is searched for first, and found when the source allows it.
        reached = compare(guarded(least=0), guarded(least=0))
        self.assertEqual((reached.status, reached.detail), ("same", ""), reached.summary())
        # Only the compiler's own template counts, and only when both sides have it.
        for name, other in (("break code", guarded(trap=BREAK)),
                            ("plain branch", guarded(guard=immediate(4, 1, 5, 0))),
                            ("other register", guarded(guard=immediate(20, 1, SP, 0)))):
            with self.subTest(name):
                self.assertNotEqual(compare(other, other).status, "same")
        self.assertNotEqual(compare(guarded(), guarded(trap=BREAK)).status, "same")
        few = replace(CFG, minimum=CFG.maximum + 1)
        self.assertEqual(compare(guarded(), guarded(), cfg=few).status, "never ran")

    def test_repeatable_feedback_reaches_full_word_from_register_memory_stub_and_io(self):
        # A 32-bit constant absent from the pool, in three steps because a word
        # formed in two is tried directly. A match branches over break.
        compare_word = (immediate(15, 0x1234, 0, 3), immediate(13, 0x5567, 3, 3), add(3, 0x111, 3),
                        immediate(4, 2, 2, 3), 0, BREAK, JR, 0)
        for prefix, calls in [((add(2, 0, 4),), ()), ((load(2, 8),), ()),
                              ((load(2, DEVICE),), ()),
                              ((add(16, 0, RA), CALL, 0, add(RA, 0, 16)), (b.Call(result="SI"),))]:
            code = image(*prefix, *compare_word)
            v = compare(code, code, calls=calls)
            self.assertEqual(v.status, "same", v)
            self.assertEqual(v, compare(code, code, calls=calls))
            self.assertEqual(v.coverage[0], (len(prefix) + len(compare_word),) * 2)

    def test_formed_words(self):
        code = image(immediate(15, 0x12, 0, 3), store(5, 4, 3), add(4, -8, 3),
                     immediate(13, 0xfff0, 3, 3), add(6, 4, 3), immediate(15, 0x34, 0, 7),
                     load(7, 8, 7), add(8, 4, 7), immediate(15, 0x56, 0, 9),
                     special(33, 4, 5, 9), add(9, 4, 9),
                     immediate(15, 0x1ff, 0, 10), immediate(13, 0xffff, 10, 10), JR, 0)
        self.assertEqual(b.formed(code.decode()), {0x11fff8, 0x12fff0})

    def test_walk_that_ends_only_at_a_formed_word(self):
        # for (p = head.next; p != &head; p = p->next) p->entry->flags;
        # Any other way out is a misaligned load, which compares nothing.
        walk = image(immediate(15, 1, 0, 3), add(3, 0x100, 3), load(4, 0, 3),
                     immediate(4, 5, 4, 3), 0, load(5, 8, 4), load(5, 12, 5),
                     immediate(4, -5, 0, 0), load(4, 0, 4), JR, 0)
        v = compare(walk, walk, result=None, cfg=replace(CFG, minimum=32, maximum=256))
        self.assertEqual(v.status, "same", v)

    def test_narrow_io_feedback_observes_sign_extension(self):
        source = ("io", 1, 0)
        values = b.Values(CFG, b.Input(42, {source: 511}), ())
        self.assertEqual(values.io_load(1, 1), 255)
        values.compare(BASE, b.ee.DOUBLE, 37)
        self.assertIn((source, 37), values.mutations)

    def test_feedback_queues_both_neighbours_and_replays(self):
        values = b.Values(CFG, b.Input(42), ())
        source = ("memory", 4)
        word = values.generate(source)
        values.compare(BASE, word, 123456)
        self.assertEqual(set(values.mutations), {(source, n) for n in range(123455, 123458)})
        left = image(JR, immediate(10, 37, 4, 2))
        right = image(JR, immediate(10, 38, 4, 2))
        v = compare(left, right, cfg=replace(CFG, minimum=32))
        self.assertEqual(v.status, "differs: return")
        log = []
        replay = compare(left, right, replay=v.inputs - 1, trace=log)
        self.assertEqual((replay.inputs, replay.detail), (1, v.detail))
        self.assertIn("overrides", log[0])
        self.assertIn("event 0", "\n".join(log))

    def test_snapshot_and_word_overlays(self):
        snapshot = b.Snapshot(42, ((8, words(9)),), ((12, words(10)),))
        code = replace(image(JR, 0), overlays=((8, words(7)),))
        for initial in (True, False):
            sample = b.Input(4, {("memory", 12): 11}, initial)
            run = b.Run(code, snapshot, b.Values(CFG, sample, ()), None)
            self.assertEqual(run.cpu.gpr[b.GP], 42)
            self.assertEqual(run.load(8, 4), 7)
            self.assertEqual(run.load(12, 4), 10 if initial else 11)
            self.assertEqual(run.load(BASE, 4), run.fetch(BASE))
            run.store(13, 1, 1)
            self.assertEqual(run.load(12, 4), 256 + (10 if initial else 11))
            again = b.Run(code, snapshot, b.Values(CFG, sample, ()), None)
            self.assertEqual(again.load(4, 4), run.load(4, 4))
            self.assertEqual(again.cpu.gpr[:], run.cpu.gpr[:])
            self.assertEqual(again.cpu.fpr[:], run.cpu.fpr[:])
            for value in again.cpu.gpr:
                self.assertEqual(value & b.ee.DOUBLE, b.ee.signed(value, 32) & b.ee.DOUBLE)

    def test_configuration(self):
        def read():
            return cb.setup_toolchain.load(cb.ROOT / "config/behaviour.toml")

        for key in read():
            for why in ("   ", None):
                config = read()
                row = config[key][0] if key == "io" else config[key]
                if why is None:
                    del row["why"]
                else:
                    row["why"] = why
                with self.assertRaisesRegex(ValueError, "why"):
                    b.Config.read(config)
        config = read()
        self.assertGreater(b.Config.read(config).minimum, 0)
        config["steps"]["value"] = 0
        with self.assertRaisesRegex(ValueError, "budget"):
            b.Config.read(config)
        with self.assertRaisesRegex(ValueError, "return address"):
            compare(image(JR, 0), image(JR, 0), cfg=replace(CFG, return_address=BASE))


class FrontEnds(unittest.TestCase):
    def test_elf_flags_gp_and_return_sentinel(self):
        data = object_file(words(JR, 0), executable=True, address=BASE, data=words(3),
                           extra=[(".reginfo", 1, 0, bytes(20) + words(17)),
                                  (".bss", 8, 3, words(9))])
        elf = elf32.Elf(data)
        snapshot = cb.memory(elf, CFG)
        self.assertEqual(snapshot.gp, 17)
        self.assertIn((BASE, words(JR, 0)), snapshot.readonly)
        self.assertIn((0, words(3)), snapshot.writable)
        self.assertIn((0, words(0)), snapshot.writable)
        with self.assertRaisesRegex(ValueError, "return address"):
            cb.memory(elf, replace(CFG, return_address=BASE))

    def test_real_discovery_uses_extra_symbols_and_relocates_overlays(self):
        data = object_file(words(JR, 0, JR, 0), executable=True, address=BASE,
                           extra=[(".reginfo", 1, 0, bytes(24))])
        self.enterContext(patch.object(hf, "original_elf", return_value=(elf32.Elf(data), "")))
        symbols = {"first": hf.Definition(BASE, True, 8), "second": hf.Definition(BASE + 8, True, 8)}
        self.enterContext(patch.object(hf, "definitions", return_value=symbols))
        self.enterContext(patch.object(hf, "load_manifest", return_value={s.address: s for s in symbols.values()}))
        segment = cb.unit_layout.Segment(0, 12, 16, ".rodata", "pair")
        layout = SimpleNamespace(units={"pair": {".rodata": segment}})
        self.enterContext(patch.object(hf, "load_layout", return_value=(layout, {})))
        self.enterContext(patch.object(cm, "sources", return_value=[Path("src/pair.cpp")]))
        normal = SimpleNamespace(functions={"first": None})
        unit = cm.matches.Unit(elf32.Elf(object_file(
            words(JR, 0, JR, add(2, 1)), [("first", 0, 8, 2, 1, 1), ("second", 8, 8, 2, 1, 1)],
            rodata=words(0), rodata_rel=[(0, 1, 2)])), ())
        compiler = Mock()
        compiler.compile.return_value = normal, True
        compiler.dump.return_value = unit, ";; Function first\n;; Function second\n"
        case, = cb.real_cases(compiler, CFG, SimpleNamespace(all=False, function=None))
        self.assertEqual(case[0], "second")
        self.assertEqual(case[1].code, words(JR, 0))
        self.assertEqual(case[2].overlays, ((12, words(BASE)),))
        self.assertEqual(case[2].rodata, (range(12, 16),))

    def test_fixture_identical_code_refused(self):
        unit = cm.matches.Unit(elf32.Elf(object_file(words(JR, 0), [("f", 0, 8, 2, 1, 1)])), ())
        compiler = Mock()
        compiler.dump.return_value = unit, ";; Function f\n"
        with self.assertRaisesRegex(ValueError, "identical placed code"):
            cb.fixture(Path("tests/behaviour/order.cpp"), compiler, CFG)

    def test_cli_totals_verdict_and_trace(self):
        tmp = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(cb, "BUILD", tmp))
        self.enterContext(patch.object(cm, "Compiler"))
        cases = self.enterContext(patch.object(cb, "real_cases"))
        cases.return_value = [("f", image(JR, 0), image(JR, 0), b.Interface(), b.Snapshot(), "same")]
        with redirect_stdout(io.StringIO()) as output:
            self.assertEqual(cb.main(["--function", "f", "--input", "0", "--verbose"]), 0)
            self.assertIn("event 0", (tmp / "trace.txt").read_text())
            self.assertIn("coverage 2/2", (tmp / "report.txt").read_text())
            cases.return_value = []
            self.assertEqual(cb.main(["--function", "absent"]), 1)
        self.assertIn("1 inputs", output.getvalue())
        self.assertIn("no such compiled function", output.getvalue())
