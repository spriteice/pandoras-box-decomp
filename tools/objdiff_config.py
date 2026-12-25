#!/usr/bin/env python3
"""Write the Windows objdiff project or an assembler input for one target."""
import argparse
import json
from pathlib import Path, PureWindowsPath
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import hash_functions
import matches
import refmap
import unit_layout

TARGET = Path("build/objdiff/target")
RETURN_TAIL = 3  # return, delay slot and possible padding
# splat writes decompiled functions for SN's assembler, which spells the VU0
# result registers without the dollar sign GNU as wants.
PREAMBLE = """.include "macro.inc"
ACC = $ACC
Q = $Q
I = $I
R = $R
.set noat
.set noreorder
.text
"""


def wsl_path(path):
    if not path.is_absolute():
        raise ValueError(f"expected an absolute worktree path: {path}")
    if isinstance(path, PureWindowsPath):
        if not path.drive.endswith(":"):
            raise ValueError(f"expected a drive letter: {path}")
        return f"/mnt/{path.drive[0].lower()}/" + "/".join(path.parts[1:])
    return path.as_posix()


def write_config(root):
    units = {}
    for source, pieces in unit_layout.make_units(root):
        inputs = [p for p in pieces if p.endswith(".cpp.o")] if pieces else [f"build/{source}.o"]
        for path in inputs:
            name = Path(path).relative_to("build/src").with_suffix("").with_suffix("").as_posix()
            units[name] = {
                "name": name,
                "target_path": f"{TARGET.as_posix()}/{name}.o",
                "base_path": path,
                "metadata": {"source_path": source},
            }
    if not units:
        raise ValueError("no sources under src/")
    project = {
        "custom_make": "wsl",
        "custom_args": ["-d", "gow-decomp", "--cd", wsl_path(root), "--",
                        "sh", "tools/limit.sh", "make", "objdiff"],
        # objdiff appends the requested object. One invocation builds both sides.
        "build_base": True,
        "build_target": False,
        "watch_patterns": ["src/**", "include/**", "asm/matchings/**"],
        "options": {"function_reloc_diffs": "all"},
        "units": list(units.values()),
    }
    output = root / "objdiff.json"
    data = (json.dumps(project, indent=2) + "\n").encode()
    if not output.exists() or output.read_bytes() != data:
        output.write_bytes(data)


def function(path, symbols):
    """Check splat's single-function file and identify return alignment padding."""
    lines = path.read_text(encoding="utf-8").splitlines()
    blocks = list(refmap.parse(str(path), lines))
    labels = [b.name for b in blocks if b.section == ".text"]
    if len(labels) != 1:
        raise ValueError(f"{path}: expected one glabel")
    name, = labels
    entry = matches.definition(name, symbols)
    address = entry.address
    tail = []
    section = ".text"
    for line in lines:
        if line.strip().startswith(".section"):
            section = line.split()[1].rstrip(",")
            continue
        if section != ".text":
            continue
        if m := hash_functions.INSTRUCTION.match(line):
            if int(m[1], 16) != address:
                raise ValueError(f"{path}: instruction address disagrees with {name}")
            address += hash_functions.WORD
            tail.append(line[m.end():].split())
        elif line.split() != ["endlabel", name]:
            # A label between the return and nop could be a branch target.
            tail.clear()
    if address - entry.address != entry.size:
        raise ValueError(f"{path}: size disagrees with {name}")

    # splat counts the alignment nop in the function. SN ends the symbol
    # after the return delay slot. Leave the padding itself in .text.
    padding = (address % matches.ALIGNMENT == 0 and len(tail) >= RETURN_TAIL
               and tail[-RETURN_TAIL] == ["jr", "$ra"] and tail[-1] == ["nop"])
    return entry.address, name, padding, [b for b in blocks if b.section != ".text"]


def assembly(root, unit, segments=None):
    folder = root / "asm" / hash_functions.MATCHINGS / unit
    symbols = hash_functions.definitions(root / "config/symbol_addrs.txt")
    functions = {}
    for path in folder.glob("*.s"):
        address, name, padding, data = function(path, symbols)
        if address in functions:
            raise ValueError(f"{path}: duplicate function address for {name}")
        lines = []
        positioned = set()
        for block in data:
            key = block.section
            seg = refmap.matching_segment(block, unit, segments or {})
            if key not in positioned:
                lines.append(f".section {key}\n.org {block.address - seg.address:#x}\n.text\n")
                positioned.add(key)
        lines.append(f'.include "{path.relative_to(root).as_posix()}"\n')
        if padding:
            lines.append(f".size {name}, . - {name} - {hash_functions.WORD}\n")
        functions[address] = "".join(lines)
    if not functions:
        raise ValueError(f"{folder}: no matching assembly, clean and re-split")
    return PREAMBLE + "".join(functions[key] for key in sorted(functions))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assembly", metavar="UNIT", help="write the unit's assembly to stdout")
    args = parser.parse_args()
    try:
        if args.assembly:
            layout = unit_layout.read(ROOT, elf=hash_functions.original_elf()[0])
            sys.stdout.write(assembly(ROOT, args.assembly, layout.units.get(args.assembly)))
        else:
            write_config(ROOT)
    except (OSError, ValueError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
