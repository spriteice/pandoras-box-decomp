#!/usr/bin/env python3
"""Find the branch targets the original padded, and sort every stray nop.

SN ee-gcc 2.95.3 emits `.p2align 3` before the first code label after each
loop-begin note (every `for`, `while` and `do`, including an empty
`do {} while (0)`), and the SN assembler fills the gap with one `nop`
(docs/compiler-survey.md#branch-target-alignment). A padded label therefore
marks a loop statement in the source just before it; an unpadded one marks
none. This tool reads the split assembly of the game region and shows both.

    python3 tools/branch_align.py [--asm asm] [--verbose]
    python3 tools/branch_align.py --function NAME

Every `nop` outside a delay slot in a compiled function is put in one class:

  pad      ends at an 8-byte boundary, right before a labelled instruction
  loop     directly before a backward branch: the R5900 short-loop fix
  hazard   the assembler's fill after a coprocessor move or compare whose
           result the next instruction reads
  bare     ends at an 8-byte boundary like padding, but no branch in the
           function reaches the next instruction
  tail     after the function's last instruction (function alignment)
  other    none of these (inline assembly); listed with --verbose, so that
           a new source of padding would show

Functions spimdisasm marks as handwritten, or that hold a handwritten
instruction, are not compiler output: they are counted and skipped. With
--function, the padded labels of one function are listed with their kind.
"""
import argparse
import collections
import glob
import os
import re
import sys
import tomllib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REGIONS = os.path.join(ROOT, "config", "regions.toml")

INSN = re.compile(r"^\s*/\* [0-9A-F]+ ([0-9A-F]{8}) [0-9A-F]{8} \*/\s+(\S+)\s*(.*)$")
FUNC = re.compile(r"^glabel (\S+)")
LABEL = re.compile(r"^\s*(?:jlabel\s+(\.L\w+)|(\.L\w+):)\s*$")
TARGET = re.compile(r"\.L([0-9A-Fa-f]{8})\b")
REGISTER = re.compile(r"\$\w+")
HANDWRITTEN = "Handwritten function"
HANDWRITTEN_INSN = "handwritten instruction"
COP_MOVES = ("mfc1", "dmfc1", "cfc1", "mfc0", "cfc2", "qmfc2")
FPU_COMPARE = re.compile(r"^c\.\w+\.[sd]$")
FPU_BRANCH = re.compile(r"^bc1[tf]l?$")
CLASSES = ("pad", "loop", "hazard", "bare", "tail", "other")

Nop = collections.namedtuple("Nop", "addr before after")
Function = collections.namedtuple("Function", "name insns handwritten")


def is_branch(mnemonic):
    """A jump or branch, which owns the next instruction as its delay slot."""
    if mnemonic == "break":
        return False
    return mnemonic.startswith("b") or mnemonic in ("j", "jal", "jalr", "jr")


class Insn:
    __slots__ = ("addr", "op", "args", "label")

    def __init__(self, addr, op, args, label):
        self.addr, self.op, self.args, self.label = addr, op, args, label


def parse(lines):
    """Yield a Function for each function in spimdisasm output."""
    name, insns, label, handwritten, marked = None, [], False, False, False
    for line in lines:
        if HANDWRITTEN in line and not INSN.match(line):
            marked = True
            continue
        m = FUNC.match(line)
        if m:
            if name is not None:
                yield Function(name, insns, handwritten)
            name, insns, label, handwritten, marked = m.group(1), [], False, marked, False
            continue
        if name is None:
            continue
        if LABEL.match(line):
            label = True
            continue
        m = INSN.match(line)
        if m:
            insns.append(Insn(int(m.group(1), 16), m.group(2), m.group(3), label))
            handwritten = handwritten or HANDWRITTEN_INSN in line
            label = False
    if name is not None:
        yield Function(name, insns, handwritten)


def branch_targets(insns):
    targets = collections.defaultdict(list)
    for ins in insns:
        if is_branch(ins.op):
            for t in TARGET.findall(ins.args):
                targets[int(t, 16)].append(ins.addr)
    return targets


def label_kind(targets, addr):
    """`loop` for a backward-branch target, `forward`, or `table` (jump table only)."""
    srcs = targets.get(addr, [])
    if any(s >= addr for s in srcs):
        return "loop"
    return "forward" if srcs else "table"


def classify(insns):
    """Return ({class: [Nop]}, {kind: [label address]}) for one function."""
    nops = collections.defaultdict(list)
    padded = collections.defaultdict(list)
    targets = branch_targets(insns)
    last = len(insns) - 1
    while last >= 0 and insns[last].op == "nop":
        last -= 1
    for i, ins in enumerate(insns):
        if ins.op != "nop" or (i > 0 and is_branch(insns[i - 1].op)):
            continue
        nxt = insns[i + 1] if i + 1 < len(insns) else None
        if i > last:
            cls = "tail"
        elif ins.addr % 8 == 4 and nxt is not None and nxt.label:
            cls = "pad"
            padded[label_kind(targets, nxt.addr)].append(nxt.addr)
        elif short_loop_nop(insns, i):
            cls = "loop"
        elif hazard_nop(insns, i):
            cls = "hazard"
        elif ins.addr % 8 == 4 and nxt is not None:
            cls = "bare"
        else:
            cls = "other"
        prev = insns[i - 1].op if i > 0 else None
        nops[cls].append(Nop(ins.addr, prev, nxt.op if nxt else None))
    return nops, padded


def short_loop_nop(insns, i):
    """True if only nops lie between insns[i] and a backward branch."""
    j = i
    while j < len(insns) and insns[j].op == "nop":
        j += 1
    if j >= len(insns) or not is_branch(insns[j].op):
        return False
    return any(int(t, 16) <= insns[j].addr for t in TARGET.findall(insns[j].args))


def hazard_nop(insns, i):
    """True if the nop separates a coprocessor result from its first reader."""
    j, k = i - 1, i + 1
    while j >= 0 and insns[j].op == "nop":
        j -= 1
    while k < len(insns) and insns[k].op == "nop":
        k += 1
    if j < 0 or k >= len(insns):
        return False
    before, after = insns[j], insns[k]
    if FPU_COMPARE.match(before.op):
        return bool(FPU_BRANCH.match(after.op))
    if before.op in COP_MOVES:
        regs = REGISTER.findall(before.args)
        return bool(regs) and regs[0] in REGISTER.findall(after.args)
    return False


def load_region(path):
    with open(path, "rb") as f:
        r = tomllib.load(f)["game_code"]
    return r["start"], r["end"]


def functions(files, start, end):
    for path in files:
        with open(path, encoding="utf-8") as f:
            for fn in parse(f):
                if fn.insns and start <= fn.insns[0].addr < end:
                    yield fn


def survey(funcs):
    totals = collections.Counter()
    kinds = collections.Counter()
    other = []
    count = padded_funcs = handwritten = 0
    for fn in funcs:
        count += 1
        if fn.handwritten:
            handwritten += 1
            continue
        nops, padded = classify(fn.insns)
        for kind, addrs in padded.items():
            kinds[kind] += len(addrs)
        padded_funcs += bool(padded)
        for cls, found in nops.items():
            totals[cls] += len(found)
        other.extend((cls, fn.name, n) for cls in ("bare", "other") for n in nops.get(cls, []))
    return count, handwritten, padded_funcs, totals, kinds, other


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--asm", default=os.path.join(ROOT, "asm"), help="split assembly folder")
    ap.add_argument("--regions", default=REGIONS)
    ap.add_argument("--function", help="list the padded labels of this function")
    ap.add_argument("--verbose", action="store_true", help="list every nop of class `bare` and `other`")
    args = ap.parse_args(argv)
    files = sorted(glob.glob(os.path.join(args.asm, "**", "*.s"), recursive=True))
    if not files:
        print(f"branch_align: no assembly under {args.asm}; split the executable first")
        return 2
    start, end = load_region(args.regions)
    if args.function:
        for fn in functions(files, start, end):
            if fn.name == args.function:
                _, padded = classify(fn.insns)
                rows = sorted((a, k) for k, addrs in padded.items() for a in addrs)
                print(f"{fn.name}: {len(rows)} padded labels")
                for addr, kind in rows:
                    print(f"  0x{addr:08X} {kind}")
                return 0
        print(f"branch_align: no function {args.function} in the game region")
        return 2
    count, handwritten, padded_funcs, totals, kinds, other = survey(functions(files, start, end))
    print(f"branch_align: {count} functions ({handwritten} handwritten, skipped); "
          f"{padded_funcs} with padded labels: {kinds['loop']} loop heads, "
          f"{kinds['forward']} forward targets, {kinds['table']} jump-table targets")
    print("branch_align: nops outside delay slots: "
          + ", ".join(f"{c} {totals[c]}" for c in CLASSES))
    if args.verbose:
        for cls, name, n in sorted(other, key=lambda o: o[2].addr):
            print(f"  {cls} {name} 0x{n.addr:08X} (after {n.before}, before {n.after})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
