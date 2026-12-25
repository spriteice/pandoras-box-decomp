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
from tests.test_vu0 import VNOP, cop2, extended, fdiv, vector

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import behaviour as b
import behaviour_rtl as rtl
import check_behaviour as cb
import check_matches as cm
import elf32
import hash_functions as hf

BASE, STACK, DEVICE = 0x1000, 0x7000, 0x5000
LOCAL = 0x9000
CFG = b.Config(STACK, range(0x2000, 0x4000), 0x8000, (range(DEVICE, DEVICE + 16),), 4, 64, 64,
               range(LOCAL, LOCAL + 4096))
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

    def test_inline_assembly_is_text(self):
        # Quotes that close on a later line, with parentheses and comment marks between.
        text = 'asm_operands/v ("\n lqc2 $vf1, 0(%0) )\n;; (\n") ("=r") 0['
        body = f"(insn ({text} (reg:SI 4 a0)]))\n(insn (use (reg/i:SI 2 v0)))\n"
        dump = f";; Function f\n{body};; Function g\n(insn (use (reg/i:HI 2 v0)))\n"
        self.assertEqual([i.result for i in rtl.read(dump, ["f", "g"]).values()], ["SI", "HI"])
        with self.assertRaisesRegex(ValueError, "dump line 5: unexpected"):
            rtl.read(dump.replace("a0)]))", "a0)])))"), ["f", "g"])
        with self.assertRaisesRegex(ValueError, "dump line 5: unterminated string"):
            rtl.read(dump.replace('") ("=r") 0[', '" "'), ["f", "g"])

    def test_structure_copy_constants_are_not_registers(self):
        # Size, alignment and variant of a movstrsi pattern.
        body = "(parallel[ (use (const_int 48 [0x30])) (use (const_int 4 [0x4])) (use (const_int 1)) ])"
        dump = f";; Function f\n(insn {body})\n(insn (use (reg/i:SI 2 v0)))\n"
        self.assertEqual(rtl.read(dump, ["f"])["f"].result, "SI")
        for bad in ("const_int 48 [0x31]", "const_int -1 [0xffffffff]", "const_double 48 [0x30]"):
            with self.subTest(bad=bad), self.assertRaisesRegex(ValueError, "dump line 2"):
                rtl.read(dump.replace("const_int 48 [0x30]", bad), ["f"])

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
        for word, kind in ((16 << 26, "COP0"), (0x4a000038, "VU0"), (19 << 26, "reserved")):
            for left, right in ((image(JR, 0, word), normal), (normal, image(JR, 0, word))):
                v = compare(left, right)
                self.assertEqual((v.inputs, v.status), (0, "unsupported"))
                self.assertIn(kind, v.detail)


class Vectors(unittest.TestCase):
    MOVE = extended(0x30)  # vmove $vf2, $vf1

    def test_registers_are_compared_where_control_leaves(self):
        plain, moved = (JR, VNOP), (self.MOVE, JR, 0)
        self.assertEqual(compare(image(*moved), image(VNOP, *moved)).status, "same")
        verdict = compare(image(*plain), image(*moved))
        self.assertEqual(verdict.status, "differs: return")
        self.assertIn("$vf2 not written vs 0x", verdict.detail)
        add_one = cop2(16, 3, 1, 1, 0x32)  # viaddi $vi3, $vi1, 1
        for word, name in ((extended(0x28), "ACC"), (add_one, "$vi3"), (cop2(6, 4, 21), "$I"),
                           (cop2(6, 4, 22), "$Q"), (cop2(6, 4, 20), "$R"),
                           (cop2(6, 0, 16), "sticky"), (extended(0x1f, 14), "clip")):
            with self.subTest(name=name):
                self.assertIn(name, compare(image(VNOP, JR, 0), image(word, JR, 0)).detail)
        for site in ((calling(), calling(self.MOVE)), (image(jump(2, 0x6000), VNOP),
                                                       image(jump(2, 0x6000), self.MOVE))):
            calls = (b.Call(),) if site[0].code == calling().code else ()
            self.assertIn("$vf2", compare(*site, calls=calls).detail)

    def test_flags_of_the_last_instruction_may_differ(self):
        # Two independent sums in either order leave the same registers.
        sums = [vector(0x28, 8, fd=3), vector(0x28, 1, fd=4)]
        self.assertEqual(compare(image(*sums, JR, 0), image(*sums[::-1], JR, 0)).status, "same")

    def test_calls_replace_every_register(self):
        read = cop2(1, 2, 2)  # qmfc2 $v0, $vf2
        ignores, relies = calling(self.MOVE, after=(read,)), calling(self.MOVE, before=(read,))
        self.assertIn("$v0", compare(ignores, relies, calls=(b.Call(),), result="TI").detail)
        self.assertEqual(compare(ignores, ignores, calls=(b.Call(),), result="TI").status, "same")

    def test_data_memory_is_shared_with_the_core(self):
        pointer = cop2(6, 0, 2)  # ctc2 $zero, $vi2
        store_one = image(pointer, extended(0x35), JR, 0)  # vsqi $vf1, ($vi2++)
        self.assertIn(f"write {LOCAL:#x}/16 only candidate",
                      compare(image(pointer, cop2(16, 2, 2, 1, 0x32), JR, 0), store_one).detail)
        read = image(pointer, extended(0x35), load(2, LOCAL - 0x10000), JR, 0)
        run = b.Run(read, b.Snapshot(), b.Values(CFG, b.Input(1), (), vectors=True), None)
        run.cpu.gpr[0] = 0
        first = run.cpu.vu.vf[1]
        for _ in range(2):
            run.cpu.step()
        self.assertEqual(run.load(LOCAL, 16), first)

    def test_hardware_registers_are_events(self):
        reads = [cop2(2, 2, 29), cop2(2, 3, 28)]
        verdict = compare(image(*reads, JR, 0), image(*reads[::-1], JR, 0))
        self.assertIn("load $vi29 vs $vi28", verdict.detail)
        write = [cop2(6, 4, 28), cop2(6, 5, 28)]
        self.assertIn("event 0 io value", compare(image(write[0], JR, 0), image(write[1], JR, 0)).detail)
        busy = image(cop2(8, 1, fn=1), 0, add(2, 1), JR, 0)
        self.assertEqual(compare(busy, busy).status, "same")

    def test_early_reads_drop_the_input_and_say_why(self):
        early = image(fdiv(0x38), cop2(2, 2, 22), JR, 0)
        late = image(fdiv(0x38), extended(0x3b, 0, 0, 0), cop2(2, 2, 22), JR, 0)
        self.assertEqual(compare(late, late).status, "same")
        self.assertIn("Q read 6 cycles too early", compare(late, early).detail)
        verdict = compare(early, early)
        self.assertEqual(verdict.status, "never ran")
        self.assertIn("(64 inputs dropped, 64 of them: ", verdict.detail)

    def test_ordinary_numbers_in_every_other_seed(self):
        for raw in (0, b.ee.WORD, 0x89abcdef):
            word = b.number(raw)
            self.assertEqual(word & 15, 0)
            self.assertIn(word >> 23 & 255, range(119, 135))
            self.assertEqual(word & b.ee.SIGN, raw & b.ee.SIGN)
        def ordinary(seed, vectors):
            values = b.Values(CFG, b.Input(seed), (), vectors=vectors)
            words = [values.generate(("memory", 4 * n)) for n in range(400)]
            return sum(w >> 23 & 255 in range(119, 135) for w in words)
        self.assertGreater(ordinary(1, True), 280)
        self.assertLess(ordinary(2, True), 150)
        self.assertEqual(ordinary(1, False), ordinary(1, False))
        self.assertLess(ordinary(1, False), 150)

    def test_code_without_vectors_draws_no_vector_registers(self):
        for vectors in (False, True):
            values = b.Values(CFG, b.Input(1), (), vectors=vectors)
            run = b.Run(image(JR, 0), b.Snapshot(), values, None)
            self.assertEqual(bool(run.vector_fields()), vectors)
            self.assertEqual(any(s[0] in ("vf", "vacc") for d in values.sources.values() for s in d),
                             vectors)
            self.assertFalse(any(s[0] == "vf" for d in values.sources.values() for s in d))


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
        # A vector register shares only its number with the high half's register.
        high, low = immediate(15, 0x12, 0, 3), add(4, 8, 3)
        for word, found in ((vector(0x28, fs=3), {0x120008}), (cop2(1, 3, 1), set()),
                            (cop2(5, 3, 1), {0x120008})):
            self.assertEqual(b.formed(image(high, word, low, JR, 0).decode()), found)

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
        config["vu0_memory"]["end"] += 16
        with self.assertRaisesRegex(ValueError, "wrong size"):
            b.Config.read(config)
        config = read()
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

    def test_dump_sections_pair_with_dropped_functions_too(self):
        data = object_file(words(JR, 0, JR, 0), executable=True, address=BASE,
                           extra=[(".reginfo", 1, 0, bytes(24))])
        self.enterContext(patch.object(hf, "original_elf", return_value=(elf32.Elf(data), "")))
        symbols = {name: hf.Definition(BASE + i*8, True, 8) for i, name in enumerate(("first", "second"))}
        self.enterContext(patch.object(hf, "definitions", return_value=symbols))
        self.enterContext(patch.object(hf, "load_manifest", return_value={s.address: s for s in symbols.values()}))
        segments = [cb.unit_layout.Segment(0, BASE, BASE + 8, "cpp", "pair/0"),
                    cb.unit_layout.Segment(0, BASE + 8, BASE + 16, "asm", "rest")]
        cut = cb.unit_layout.Cut("pair", range(BASE, BASE + 64), BASE + 32, BASE + 56, segments[:1],
                                 (segments[1],), frozenset(["unused"]))
        self.enterContext(patch.object(hf, "load_layout", return_value=(SimpleNamespace(units={"pair": cut}), {})))
        self.enterContext(patch.object(cm, "sources", return_value=[Path("src/pair.cpp")]))
        self.enterContext(patch.object(cb.pieces.tomllib, "loads", return_value={"pair": []}))
        names = [("first", 0, 8, 2, 1, 1), ("unused", 8, 8, 2, 1, 1), ("second", 16, 8, 2, 1, 1)]
        normal = cm.matches.Unit(elf32.Elf(object_file(words(JR, 0, JR, 1), names[:2])), ())
        near = cm.matches.Unit(elf32.Elf(object_file(words(JR, 0, JR, 1, JR, add(2, 1)), names)), ())
        compiler = Mock()
        compiler.compile.return_value = normal, True
        compiler.dump.return_value = near, "".join(f";; Function {name[0]}\n" for name in names)
        case, = cb.real_cases(compiler, CFG, SimpleNamespace(all=False, function=None))
        self.assertEqual(case[0], "second")
        # The third section of the dump, although the plan keeps two functions.
        self.assertEqual(case[3].line, 3)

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
