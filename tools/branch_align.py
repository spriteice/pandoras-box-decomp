#!/usr/bin/env python3
"""Check the original's branch-target padding against the compiler's rule.

SN ee-gcc 2.95.3 emits `.p2align 3` before the first code label that follows
each loop-begin note (every `for`, `while` and `do`, including an empty
`do {} while (0)`), and the SN assembler fills the gap with one `nop`
(docs/compiler-survey.md#branch-target-alignment). The binary does not show
where the loop notes were, so this tool checks what it can see: that every
`nop` outside a delay slot in the game region is either that padding or one
of the other nops the toolchain emits.

    python3 tools/branch_align.py [--asm asm] [--verbose]

Each such nop is put in one class:

  pad    ends at an 8-byte boundary, right before a labelled instruction
  loop   directly before a backward branch: the R5900 short-loop fix
  fpu    between a floating-point compare and the branch that reads it
  tail   after the function's last instruction (function alignment)
  other  none of these: the check fails and lists them

It also counts the labels the original padded, by kind. Only totals and
problems are printed; --verbose lists every `other` nop.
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
FPU_COMPARE = re.compile(r"^c\.\w+\.[sd]$")
FPU_BRANCH = re.compile(r"^bc1[tf]l?$")


def is_branch(mnemonic):
    """A jump or branch, which owns the next instruction as its delay slot."""
    if mnemonic == "break":
        return False
    return mnemonic.startswith("b") or mnemonic in ("j", "jal", "jalr", "jr")


Nop = collections.namedtuple("Nop", "addr before after")


class Insn:
    __slots__ = ("addr", "op", "args", "label")

    def __init__(self, addr, op, args, label):
        self.addr, self.op, self.args, self.label = addr, op, args, label


def parse(lines):
    """Yield (name, [Insn]) for each function in spimdisasm output."""
    name, insns, label = None, [], False
    for line in lines:
        m = FUNC.match(line)
        if m:
            if name is not None:
                yield name, insns
            name, insns, label = m.group(1), [], False
            continue
        if name is None:
            continue
        if LABEL.match(line):
            label = True
            continue
        m = INSN.match(line)
        if m:
            insns.append(Insn(int(m.group(1), 16), m.group(2), m.group(3), label))
            label = False
    if name is not None:
        yield name, insns


def classify(insns):
    """Return ({class: [Nop]}, {kind: count}) for one function.

    kind counts the padded labels: `loop` for a backward-branch target,
    `forward` for a forward-branch target, `table` for a label reached only
    from a jump table.
    """
    nops = collections.defaultdict(list)
    kinds = collections.Counter()
    last = len(insns) - 1
    while last >= 0 and insns[last].op == "nop":
        last -= 1
    targets = collections.defaultdict(list)
    for ins in insns:
        if is_branch(ins.op):
            for t in TARGET.findall(ins.args):
                targets[int(t, 16)].append(ins.addr)
    for i, ins in enumerate(insns):
        if ins.op != "nop" or (i > 0 and is_branch(insns[i - 1].op)):
            continue
        nxt = insns[i + 1] if i + 1 < len(insns) else None
        if i > last:
            cls = "tail"
        elif ins.addr % 8 == 4 and nxt is not None and nxt.label:
            cls = "pad"
            srcs = targets.get(nxt.addr, [])
            if any(s >= nxt.addr for s in srcs):
                kinds["loop"] += 1
            elif srcs:
                kinds["forward"] += 1
            else:
                kinds["table"] += 1
        elif short_loop_nop(insns, i):
            cls = "loop"
        elif fpu_hazard_nop(insns, i):
            cls = "fpu"
        else:
            cls = "other"
        prev = insns[i - 1].op if i > 0 else None
        nops[cls].append(Nop(ins.addr, prev, nxt.op if nxt else None))
    return nops, kinds


def short_loop_nop(insns, i):
    """True if only nops lie between insns[i] and a backward branch."""
    j = i
    while j < len(insns) and insns[j].op == "nop":
        j += 1
    if j >= len(insns) or not is_branch(insns[j].op):
        return False
    return any(int(t, 16) <= insns[j].addr for t in TARGET.findall(insns[j].args))


def fpu_hazard_nop(insns, i):
    """True if the nop separates a floating-point compare from its branch."""
    j, k = i - 1, i + 1
    while j >= 0 and insns[j].op == "nop":
        j -= 1
    while k < len(insns) and insns[k].op == "nop":
        k += 1
    if j < 0 or k >= len(insns):
        return False
    return bool(FPU_COMPARE.match(insns[j].op)) and bool(FPU_BRANCH.match(insns[k].op))


def load_region(path):
    with open(path, "rb") as f:
        r = tomllib.load(f)["game_code"]
    return r["start"], r["end"]


def check(files, start, end):
    totals = collections.Counter()
    kinds = collections.Counter()
    other = []
    funcs = padded_funcs = 0
    for path in files:
        with open(path, encoding="utf-8") as f:
            for name, insns in parse(f):
                if not insns or not (start <= insns[0].addr < end):
                    continue
                funcs += 1
                nops, k = classify(insns)
                kinds.update(k)
                if nops.get("pad"):
                    padded_funcs += 1
                for cls, found in nops.items():
                    totals[cls] += len(found)
                other.extend((name, n) for n in nops.get("other", []))
    return funcs, padded_funcs, totals, kinds, other


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--asm", default=os.path.join(ROOT, "asm"), help="split assembly folder")
    ap.add_argument("--regions", default=REGIONS)
    ap.add_argument("--verbose", action="store_true", help="list every unexplained nop")
    args = ap.parse_args(argv)
    files = sorted(glob.glob(os.path.join(args.asm, "**", "*.s"), recursive=True))
    if not files:
        print(f"branch_align: no assembly under {args.asm}; split the executable first")
        return 2
    start, end = load_region(args.regions)
    funcs, padded_funcs, totals, kinds, other = check(files, start, end)
    print(f"branch_align: {funcs} functions, {padded_funcs} with padded labels; "
          f"padded labels: {kinds['loop']} loop heads, {kinds['forward']} forward targets, "
          f"{kinds['table']} jump-table targets")
    print("branch_align: nops outside delay slots: "
          + ", ".join(f"{c} {totals[c]}" for c in ("pad", "loop", "fpu", "tail", "other")))
    if other:
        print(f"branch_align: FAIL: {len(other)} nops are not explained by the toolchain's rules")
        if args.verbose:
            pairs = collections.Counter((n.before, n.after) for _, n in other)
            for (before, after), count in pairs.most_common():
                print(f"  {count:5d} after {before}, before {after}")
        for name, n in other if args.verbose else other[:10]:
            print(f"  {name} 0x{n.addr:08X} (after {n.before}, before {n.after})")
        return 1
    print("branch_align: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
