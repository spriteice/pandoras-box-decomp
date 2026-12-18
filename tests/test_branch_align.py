"""tools/branch_align.py: sorting the nops of split assembly."""
import io
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import branch_align  # noqa: E402


def insn(addr, text, delay=False):
    # The spimdisasm layout: offset, address and word in a comment, then the
    # instruction; a delay slot is indented one more space.
    pad = "   " if delay else "  "
    return f"    /* {addr - 0xFF000:X} {addr:08X} 00000000 */{pad}{text}"


def function(name, body):
    return "\n".join([f"glabel {name}", *body, f"endlabel {name}", ""])


def classes(body):
    fn = list(branch_align.parse(function("f", body).splitlines()))[0]
    nops, padded = branch_align.classify(fn.insns)
    return ({k: [hex(n.addr) for n in v] for k, v in nops.items()},
            {k: len(v) for k, v in padded.items()})


class Classify(unittest.TestCase):
    def test_padding_before_forward_target(self):
        nops, kinds = classes([
            insn(0x100000, "bnez $v0, .L00100010"),
            insn(0x100004, "nop", delay=True),
            insn(0x100008, "daddu $v0, $s0, $zero"),
            insn(0x10000C, "nop"),
            "  .L00100010:",
            insn(0x100010, "jr $ra"),
            insn(0x100014, "nop", delay=True),
        ])
        self.assertEqual(nops, {"pad": ["0x10000c"]})
        self.assertEqual(kinds, {"forward": 1})

    def test_padding_before_loop_head(self):
        nops, kinds = classes([
            insn(0x100000, "blez $a3, .L00100018"),
            insn(0x100004, "daddu $a1, $zero, $zero", delay=True),
            insn(0x100008, "lw $v0, 0x0($a0)"),
            insn(0x10000C, "nop"),
            "  .L00100010:",
            insn(0x100010, "bnez $a0, .L00100010"),
            insn(0x100014, "addu $a1, $a1, $v0", delay=True),
            "  .L00100018:",
            insn(0x100018, "jr $ra"),
            insn(0x10001C, "nop", delay=True),
        ])
        self.assertEqual(nops, {"pad": ["0x10000c"]})
        self.assertEqual(kinds, {"loop": 1})

    def test_padding_before_jump_table_target(self):
        nops, kinds = classes([
            insn(0x100000, "jr $v0"),
            insn(0x100004, "nop", delay=True),
            insn(0x100008, "daddu $v0, $zero, $zero"),
            insn(0x10000C, "nop"),
            "  jlabel .L00100010",
            insn(0x100010, "jr $ra"),
            insn(0x100014, "nop", delay=True),
        ])
        self.assertEqual(nops, {"pad": ["0x10000c"]})
        self.assertEqual(kinds, {"table": 1})

    def test_misaligned_nop_before_label_is_not_padding(self):
        # Ends at a 4-byte boundary: alignment to 8 cannot have put it there.
        nops, _ = classes([
            insn(0x100000, "bnez $v0, .L0010000C"),
            insn(0x100004, "nop", delay=True),
            insn(0x100008, "nop"),
            "  .L0010000C:",
            insn(0x10000C, "jr $ra"),
            insn(0x100010, "nop", delay=True),
        ])
        self.assertEqual(nops, {"other": ["0x100008"]})

    def test_delay_slot_nops_are_not_counted(self):
        nops, _ = classes([
            insn(0x100000, "jal func"),
            insn(0x100004, "nop", delay=True),
            insn(0x100008, "jr $ra"),
            insn(0x10000C, "nop", delay=True),
        ])
        self.assertEqual(nops, {})

    def test_bare_alignment_without_label(self):
        # Shaped like padding, but nothing in the function branches past it.
        nops, _ = classes([
            insn(0x100000, "addiu $sp, $sp, 0x10"),
            insn(0x100004, "nop"),
            insn(0x100008, "jr $ra"),
            insn(0x10000C, "nop", delay=True),
        ])
        self.assertEqual(nops, {"bare": ["0x100004"]})

    def test_break_does_not_own_a_delay_slot(self):
        nops, _ = classes([
            insn(0x100000, "daddu $v0, $zero, $zero"),
            insn(0x100004, "break 7"),
            insn(0x100008, "nop"),
            insn(0x10000C, "jr $ra"),
            insn(0x100010, "nop", delay=True),
        ])
        self.assertEqual(nops, {"other": ["0x100008"]})

    def test_short_loop_nops(self):
        nops, _ = classes([
            "  .L00100000:",
            insn(0x100000, "lw $v0, 0x0($a0)"),
            insn(0x100004, "nop"),
            insn(0x100008, "nop"),
            insn(0x10000C, "bnez $v0, .L00100000"),
            insn(0x100010, "addiu $a0, $a0, 0x4", delay=True),
            insn(0x100014, "jr $ra"),
            insn(0x100018, "nop", delay=True),
        ])
        self.assertEqual(nops, {"loop": ["0x100004", "0x100008"]})

    def test_nop_before_forward_branch_is_not_short_loop(self):
        nops, _ = classes([
            insn(0x100000, "daddu $v0, $zero, $zero"),
            insn(0x100004, "lw $v0, 0x0($a0)"),
            insn(0x100008, "nop"),
            insn(0x10000C, "bnez $v0, .L00100014"),
            insn(0x100010, "nop", delay=True),
            "  .L00100014:",
            insn(0x100014, "jr $ra"),
            insn(0x100018, "nop", delay=True),
        ])
        self.assertEqual(nops, {"other": ["0x100008"]})

    def test_coprocessor_move_hazard(self):
        nops, _ = classes([
            insn(0x100000, "mfc1 $s2, $f0"),
            insn(0x100004, "nop"),
            insn(0x100008, "bnez $s2, .L00100010"),
            insn(0x10000C, "nop", delay=True),
            "  .L00100010:",
            insn(0x100010, "jr $ra"),
            insn(0x100014, "nop", delay=True),
        ])
        self.assertEqual(nops, {"hazard": ["0x100004"]})

    def test_coprocessor_move_without_reader_is_not_hazard(self):
        nops, _ = classes([
            insn(0x100000, "daddu $v0, $zero, $zero"),
            insn(0x100004, "mfc1 $s2, $f0"),
            insn(0x100008, "nop"),
            insn(0x10000C, "jr $ra"),
            insn(0x100010, "daddu $v0, $zero, $zero", delay=True),
        ])
        self.assertEqual(nops, {"other": ["0x100008"]})

    def test_fpu_compare_hazard(self):
        nops, _ = classes([
            insn(0x100000, "c.lt.s $f0, $f1"),
            insn(0x100004, "nop"),
            insn(0x100008, "bc1t .L00100010"),
            insn(0x10000C, "nop", delay=True),
            "  .L00100010:",
            insn(0x100010, "jr $ra"),
            insn(0x100014, "nop", delay=True),
        ])
        self.assertEqual(nops, {"hazard": ["0x100004"]})

    def test_tail_nops(self):
        nops, _ = classes([
            insn(0x100000, "jr $ra"),
            insn(0x100004, "daddu $v0, $zero, $zero", delay=True),
            insn(0x100008, "nop"),
            insn(0x10000C, "nop"),
        ])
        self.assertEqual(nops, {"tail": ["0x100008", "0x10000c"]})


PADDED = function("func", [
    insn(0x100000, "bnez $v0, .L00100010"),
    insn(0x100004, "nop", delay=True),
    insn(0x100008, "daddu $v0, $s0, $zero"),
    insn(0x10000C, "nop"),
    "  .L00100010:",
    insn(0x100010, "jr $ra"),
    insn(0x100014, "nop", delay=True),
])

STRAY = function("stray", [
    insn(0x100018, "nop"),
    insn(0x10001C, "nop"),
    insn(0x100020, "jr $ra"),
    insn(0x100024, "nop", delay=True),
])


class Main(unittest.TestCase):
    def run_main(self, text, *extra, start=0x100000, end=0x200000):
        with tempfile.TemporaryDirectory() as d:
            os.mkdir(os.path.join(d, "asm"))
            with open(os.path.join(d, "asm", "text.s"), "w", encoding="utf-8") as f:
                f.write(text)
            regions = os.path.join(d, "regions.toml")
            with open(regions, "w", encoding="utf-8") as f:
                f.write(f"[game_code]\nstart = 0x{start:X}\nend = 0x{end:X}\n")
            out = io.StringIO()
            with redirect_stdout(out):
                code = branch_align.main(["--asm", os.path.join(d, "asm"), "--regions", regions, *extra])
            return code, out.getvalue()

    def test_counts_padded_labels_and_classes(self):
        code, out = self.run_main(PADDED + STRAY)
        self.assertEqual(code, 0)
        self.assertIn("2 functions (0 handwritten, skipped); 1 with padded labels", out)
        self.assertIn("0 loop heads, 1 forward targets, 0 jump-table targets", out)
        self.assertIn("pad 1, loop 0, hazard 0, bare 1, tail 0, other 1", out)

    def test_verbose_lists_other_nops(self):
        _, out = self.run_main(PADDED + STRAY, "--verbose")
        self.assertIn("other stray 0x00100018 (after None, before nop)", out)
        self.assertIn("bare stray 0x0010001C (after nop, before jr)", out)

    def test_functions_outside_the_region_are_skipped(self):
        _, out = self.run_main(PADDED, start=0x200000, end=0x300000)
        self.assertIn("0 functions", out)

    def test_handwritten_functions_are_skipped(self):
        text = "/* Handwritten function */\n" + STRAY + function("inline", [
            insn(0x100028, "nop"),
            insn(0x10002C, "sync /* handwritten instruction */"),
            insn(0x100030, "jr $ra"),
            insn(0x100034, "nop", delay=True),
        ]) + PADDED
        _, out = self.run_main(text)
        self.assertIn("3 functions (2 handwritten, skipped)", out)
        self.assertIn("bare 0, tail 0, other 0", out)

    def test_function_lists_padded_labels(self):
        code, out = self.run_main(PADDED + STRAY, "--function", "func")
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines(), ["func: 1 padded labels", "  0x00100010 forward"])

    def test_unknown_function(self):
        code, _ = self.run_main(PADDED, "--function", "missing")
        self.assertEqual(code, 2)

    def test_no_assembly(self):
        with tempfile.TemporaryDirectory() as d:
            out = io.StringIO()
            with redirect_stdout(out):
                code = branch_align.main(["--asm", d])
        self.assertEqual(code, 2)


if __name__ == "__main__":
    unittest.main()
