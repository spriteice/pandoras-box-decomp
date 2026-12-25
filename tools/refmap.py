#!/usr/bin/env python3
"""Map calls, references and tables in the verified executable's splat split."""
import argparse
import ast
from bisect import bisect_right
from collections import Counter
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
from struct import Struct
import sys
import time
import tomllib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import elf32
import hash_functions as hf
import matches
import unit_layout
import unit_pieces

DATA = (*unit_layout.DATA, ".bss")
SECTIONS = unit_layout.SECTIONS
ACCESS = {
    "read": "lb lbu lh lhu lw lwu lwl lwr ld ldl ldr lq lwc1 ldc1 lqc2".split(),
    "write": "sb sh sw swl swr sd sdl sdr sq swc1 sdc1 sqc2".split(),
    "address": "addiu addi daddiu ori".split(),
}
SLOT_HEADER = Struct("<hh")
SYMBOL = r"[a-zA-Z_.$][\w.$]*"
NUMBER = r"(?:0[xX][a-fA-F0-9]+|[0-9]+)"
LINK_SYMBOLS = ("undefined_funcs_auto.txt", "undefined_syms_auto.txt", "link_symbols.txt")
EXPRESSION = re.compile(rf"({SYMBOL})(?:\s*([+-])\s*({NUMBER}))?")
RELOCATION = re.compile(r"%(\w+)\(([^()]+)\)")
ROW = re.compile(r"/\* +(?:[\da-fA-F]+ +)?([\da-fA-F]{8})(?: +[\da-fA-F]{8})? +\*/"
                 r"\s+([a-z][\w.]*|\.\w+)(?:\s+(.*))?")
HEADER = re.compile(rf"(glabel|dlabel)\s+({SYMBOL})")
LOCAL = re.compile(rf"(?:(?:jlabel|alabel)\s+({SYMBOL})|({SYMBOL}):)")
META = re.compile(rf"nonmatching\s+({SYMBOL})(?:,\s*({NUMBER}))?")
SKIP = re.compile(r'\.include\s+"[^"]+"|\.set\s+(?:noat|noreorder)|\.align\s+\d+|'
                  r'/\*(?:(?!\*/).)*\*/')
RERUN = "rerun hash_functions.py --check"


def hexaddr(value):
    return f"0x{value:08X}"


@dataclass
class Row:
    address: int
    op: str
    arg: str
    where: str


@dataclass
class Block:
    name: str
    section: str
    file: str
    where: str
    declared_size: int | None
    first: int
    last: int | None = None
    address: int | None = None
    end: int | None = None
    code_end: int | None = None
    rows: list[Row] = field(default_factory=list)
    labels: dict[str, int] = field(default_factory=dict)


def parse(file, lines, *, instructions=None):
    """Parse one asm-relative file. Keep only relevant instructions and all data."""
    section = ".text"  # matchings files inherit the including unit's section
    block = meta = None
    pending = []
    ended = binary = False

    def finish():
        if pending or (block and block.address is None and not binary):
            raise ValueError(f"{block.where}: label missing addressed line")
        if block and not binary:
            yield block

    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            continue
        where = f"{file}:{number}"
        if m := ROW.fullmatch(line):
            addr, op, arg = int(m[1], 16), m[2], m[3] or ""
            if not block or binary or (ended and (section != ".text" or op != "nop")):
                raise ValueError(f"{where}: unexpected {op} outside label")
            block.last = number
            if block.address is None:
                block.address = addr
            if section == ".text":
                if block.end is not None and addr != block.end:
                    raise ValueError(f"{where}: discontinuous instructions")
                block.end = addr + hf.WORD
                if op != "nop" or pending:
                    block.code_end = block.end
                for label in pending:
                    block.labels[label] = addr
                pending.clear()
                arg = arg.partition("#")[0].partition("/*")[0].strip()
                if op.startswith(".") and (op != ".word" or not re.fullmatch(NUMBER, arg)):
                    raise ValueError(f"{where}: unknown text directive {line}")
                if instructions is not None:
                    instructions.setdefault(block.name, []).append(Row(addr, op, arg, where))
                if op not in ("jal", "j", "jr", "jalr") and "%" not in arg:
                    continue
            block.rows.append(Row(addr, op, arg, where))
        elif SKIP.fullmatch(line):
            continue
        elif m := re.fullmatch(r'\.section\s+(\.\w+)(?:,\s*"\w+")?', line):
            if m[1] not in SECTIONS:
                raise ValueError(f"{where}: unknown section {m[1]}")
            yield from finish()
            section, block, binary = m[1], None, False
        elif m := META.fullmatch(line):
            if meta:
                raise ValueError(f"{where}: missing label for {meta[0]}")
            meta = m[1], int(m[2], 0) if m[2] else None, where
        elif m := HEADER.fullmatch(line):
            yield from finish()
            if (m[1] == "glabel") != (section == ".text") or (meta and meta[0] != m[2]):
                raise ValueError(f"{where}: inconsistent {line} in {section}")
            block = Block(m[2], section, file, where, meta[1] if meta else None, number)
            meta = None
            ended = binary = False
        elif m := LOCAL.fullmatch(line):
            label = m[1] or m[2]
            if (not block or section != ".text" or ended
                    or label in block.labels or label in pending):
                raise ValueError(f"{where}: unexpected or duplicate {label}")
            pending.append(label)
        elif m := re.fullmatch(rf"(endd?label)\s+({SYMBOL})", line):
            if (not block or ended or block.name != m[2]
                    or (m[1] == "endlabel") != (section == ".text")):
                raise ValueError(f"{where}: unexpected {line}")
            block.last = number
            ended = True
        elif (re.fullmatch(r'\.incbin\s+"[^"]+"', line) and block and section in DATA
              and not binary and not ended and block.address is None):
            # Opaque databin segments also declare .data, but have no VRAM rows.
            binary = True
        else:
            raise ValueError(f"{where}: unknown line {line}")
    yield from finish()
    if meta:
        raise ValueError(f"{meta[2]}: missing label for {meta[0]}")


def matching_segment(block, unit, segments):
    """Validate the complete extent of every directive, including the last."""
    key = block.section
    seg = segments.get(key)
    if not seg:
        raise ValueError(f"{block.where}: no {key} entry for {unit}")
    cursor = seg.address
    for row in block.rows:
        if row.op == ".word" and EXPRESSION.fullmatch(row.arg):
            width = hf.WORD  # local labels are resolved after parsing all files
        else:
            _, _, width = data_value(row, {})
        if not cursor <= row.address < row.address + width <= seg.end:
            raise ValueError(f"{row.where}: outside configured {key} for {unit}")
        cursor = row.address + width
    return seg


def select_data(blocks, layout):
    """Prefer the matching file for unit data. Verify any standalone copy."""
    def rows(block):
        return [(r.address, r.op, r.arg) for r in block.rows]

    copies = {}
    for b in blocks:
        if b.section not in unit_layout.DATA:
            yield b
            continue
        matching = b.file.startswith(hf.MATCHINGS + "/")
        if matching:
            unit = Path(b.file).parent.relative_to(hf.MATCHINGS).as_posix()
            matching_segment(b, unit, layout.units.get(unit, {}))
        pair = copies.setdefault(b.address, {})
        if matching in pair:
            raise ValueError(f"{b.where}: duplicate {b.section} at {hexaddr(b.address)}")
        pair[matching] = b
    for pair in copies.values():
        if len(pair) == 2:
            a, b = pair[True], pair[False]
            if (not b.file.startswith("data/") or a.section != b.section
                    or a.name != b.name or rows(a) != rows(b)):
                raise ValueError(f"{b.where}: conflicting copy of {a.where}")
        yield pair.get(True) or pair[False]


def expression(arg, where):
    m = EXPRESSION.fullmatch(arg)
    if not m:
        raise ValueError(f"{where}: invalid symbol expression {arg}")
    return m[1], int(m[2] + m[3], 0) if m[2] else 0


def lookup(symbols, name, where):
    if name not in symbols:
        raise ValueError(f"{where}: unknown symbol {name}")
    return symbols[name]


def data_value(row, symbols):
    """Return scalar value, optional referenced symbol and storage size."""
    op, arg = row.op, row.arg
    try:
        if op == ".asciz" and re.fullmatch(r'"(?:[^"\\]|\\.)*"', arg):
            value = ast.literal_eval(arg)
            return value, None, len(value.encode()) + 1
        if op in (".float", ".double"):
            return float(arg), None, 4 if op == ".float" else 8
        if op == ".space":
            size = int(arg, 0)
            return size, None, size
        if op == ".word" and EXPRESSION.fullmatch(arg):
            name, addend = expression(arg, row.where)
            return lookup(symbols, name, row.where) + addend, name, hf.WORD
        if op in (".byte", ".short", ".word"):
            return int(arg, 0), None, {".byte": 1, ".short": 2, ".word": hf.WORD}[op]
    except (SyntaxError, ValueError) as error:
        raise ValueError(f"{row.where}: {op} {arg}: {error}") from error
    raise ValueError(f"{row.where}: invalid data directive {op} {arg}")


def vtable(words, functions):
    if len(words) < 4 or len(words) % 2:
        return []
    slots = []
    for index in range(0, len(words), 2):
        (header, symbol), (pointer, _) = words[index:index+2]
        if symbol or (pointer and pointer not in functions):
            return []
        delta, method = SLOT_HEADER.unpack(matches.U32.pack(header & matches.WORD_MASK))
        slots.append(dict(slot=index // 2, delta=delta, index=method,
                          function=functions.get(pointer) if pointer else None))
    return slots if any(s["function"] for s in slots) else []


def jump_entries(words, size, end, alignment, symbols, locals_):
    """Return the code-label words and the zero padding after them, or None.

    The compiler aligns the next object's data, and splat leaves the zero
    words that fill the gap inside the label before it. Trailing zeros count
    as padding only when they stop short of the next label's alignment,
    which the section's own alignment bounds."""
    if not words or len(words) * hf.WORD != size:
        return None
    count = 0
    while count < len(words):
        value, sym = words[count]
        if sym not in locals_ or value != symbols[sym]:
            break
        count += 1
    padding = (len(words) - count) * hf.WORD
    if not count or any(word != (0, None) for word in words[count:]):
        return None
    if padding and padding >= min(end & -end, alignment):
        return None
    return words[:count], padding


def section_padding(sections, name):
    """Only the gap up to the next ELF section can hold splat's extra padding."""
    end = sections[name].stop
    return range(end, min((s.start for s in sections.values() if s.start >= end), default=end))


def classify(block, end, symbols, locals_, functions, padding, alignment, sites, text, findings):
    size = end - block.address
    if size <= 0 or (block.section == ".bss" and block.declared_size != size):
        raise ValueError(f"{block.where}: invalid size for {block.name}, expected {size}")
    strings, words, targets, pointers = [], [], set(), []
    cursor = block.address
    for row in block.rows:
        value, symbol, width = data_value(row, symbols)
        # splat fills the gap between ELF sections with explicit zero bytes.
        if row.address in padding and row.op == ".byte" and value == 0 and row.address == cursor:
            cursor += width
            continue
        if block.section == ".bss" and (row.op != ".space" or width != size):
            raise ValueError(f"{row.where}: .space differs from nonmatching size")
        if row.address < cursor or row.address + width > end or width <= 0:
            raise ValueError(f"{row.where}: invalid entry range in {block.name}")
        cursor = row.address + width
        if row.op == ".asciz":
            strings.append(dict(address=hexaddr(row.address), text=value))
        if row.op == ".word":
            words.append((value, symbol))
            if symbol:
                sites[row.address] = value
                targets.add(symbol)
                pointers.append(dict(address=hexaddr(row.address), symbol=symbol, target=hexaddr(value)))

    record = dict(address=hexaddr(block.address), size=size, section=block.section,
                  kind="bss" if block.section == ".bss" else "data",
                  referenced_by=[], pointed_to_by=[])
    if table := jump_entries(words, size, end, alignment, symbols, locals_):
        entries, zeros = table
        record.update(kind="jump_table", padding=zeros,
                      entries=[dict(symbol=sym, address=hexaddr(value)) for value, sym in entries])
    elif len(words) * hf.WORD == size and (slots := vtable(words, functions)):
        record.update(kind="vtable", entries=slots,
                      interior_null=any(s["function"] is None for s in slots[1:-1]),
                      adjusted=any(s["delta"] or s["index"] for s in slots))
        targets.update(s["function"] for s in slots if s["function"])
    elif targets:
        record.update(kind="pointer_table", pointers=pointers)
    elif strings:
        record.update(kind="string" if len(strings) == 1 else "strings")
    # splat may leave a virtual method inside another function and print
    # its address as a literal. Flag the boundary without accepting the slot.
    if (record["kind"] in ("pointer_table", "data") and len(words) * hf.WORD == size
            and len(words) >= 6 and len(words) % 2 == 0
            and words[0:2] == words[-2:] == [(0, None)] * 2
            and all(w == (0, None) for w in words[::2])
            and all(p in text or not p for p, _ in words[1::2])):
        for slot, (pointer, _) in enumerate(words[1::2]):
            if pointer and pointer not in functions:
                findings.append(finding("vtable_nonstart", block.address, block.name,
                                        f"slot {slot} points inside .text at {hexaddr(pointer)}"))
    if strings:
        record["entries"] = strings
    record["points_to"] = sorted(targets)
    return record


def finding(kind, address, symbol, detail):
    return dict(kind=kind, address=hexaddr(address), symbol=symbol, detail=detail)


def function_record(block, records, regions, padding):
    record = records.get(block.address)
    if not record:
        raise ValueError(f"{block.where}: {block.name} has no record, {RERUN}")
    if (min(block.end, padding.start) != block.address + record.size
            or block.end > padding.stop or (block.code_end or 0) > padding.start):
        raise ValueError(f"{block.where}: {block.name} coverage differs from record, {RERUN}")
    region = next((key for key, r in regions.items()
                   if r["start"] <= block.address < r["end"]), None)
    return dict(address=hexaddr(block.address), size=record.size, region=region,
                file=block.file, decompiled=block.file.startswith(hf.MATCHINGS + "/"),
                calls=[], tail_calls=[], called_by=[], tail_called_by=[],
                indirect_calls=0, indirect_jumps=0, jump_sites=[], references=[], address_taken_by=[],
                pointed_to_by=[], jump_tables=[], vtables=[], strings=[])


class Map:
    def __init__(self, blocks, sections, alignments, records, regions, definitions):
        self.sections = sections
        self.symbols = {key: value.address for key, value in definitions.items()}
        self.functions = {}
        self.data = {}
        self.findings = []
        self.sites = {}  # Function -> (instruction offset, relocation type) -> target
        self.access_sites = {}  # Exact instruction sites, including GP-relative accesses.
        self.data_sites = {}
        self.locations = {}  # Original glabel or dlabel, including the selected data copy.
        self.starts = {}
        self.labels = {}
        locals_ = {}
        defined = set()
        padding = {key: section_padding(sections, key) for key in sections}
        blocks = sorted(blocks, key=lambda b: b.address)
        for block in blocks:
            for name, address in [(block.name, block.address), *block.labels.items()]:
                if name in defined or self.symbols.get(name, address) != address:
                    raise ValueError(f"{block.where}: duplicate or inconsistent {name}")
                defined.add(name)
                self.symbols[name] = address
            locals_.update(block.labels)
            if self.section(block.address) != block.section or block.address in self.labels:
                raise ValueError(f"{block.where}: invalid {block.section} start for {block.name}")
            self.labels[block.address] = block.name
            self.locations[block.name] = (block.file, block.first, block.last)
            if block.section == ".text":
                self.starts[block.address] = block.name
                self.functions[block.name] = function_record(block, records, regions, padding[".text"])
        missing = records.keys() - self.starts.keys()
        if missing:
            raise ValueError(f"no glabel for record at {hexaddr(min(missing))}, {RERUN}")
        self.addresses = sorted(self.labels)
        for index, block in enumerate(blocks):
            if block.section == ".text":
                continue
            limit = sections[block.section].stop
            end = min(limit, blocks[index+1].address) if index+1 < len(blocks) else limit
            self.data[block.name] = classify(block, end, self.symbols, locals_, self.starts,
                                             padding[block.section], alignments[block.section],
                                             self.data_sites, sections[".text"], self.findings)
        for name, d in self.data.items():
            for target in d["points_to"]:
                item = self.functions.get(target) or self.data.get(target)
                if item:
                    item["pointed_to_by"].append(name)
            if d["kind"] == "vtable":
                for slot in d["entries"]:
                    if target := slot["function"]:
                        self.functions[target]["vtables"].append(dict(table=name, slot=slot["slot"]))
        for block in blocks:
            if block.section == ".text":
                self.scan(block)
        self.check_tables()
        self.findings.sort(key=lambda f: (f["kind"], f["address"], f["symbol"], f["detail"]))

    def section(self, address):
        return next((name for name, span in self.sections.items() if address in span), None)

    def containing(self, address, section):
        i = bisect_right(self.addresses, address) - 1
        if i < 0 or self.addresses[i] not in self.sections[section]:
            raise ValueError(f"{hexaddr(address)}: no covering label in {section}")
        return self.labels[self.addresses[i]], address - self.addresses[i]

    def scan(self, block):
        name = block.name
        f = self.functions[name]
        sites = self.sites[name] = {}
        highs, lows = [], set()
        refs, uses = Counter(), Counter()
        tables = []
        for row in block.rows:
            op, arg, addr = row.op, row.arg, row.address
            offset = addr - block.address
            if op in ("jal", "j"):
                target = lookup(self.symbols, arg, row.where)
                callee = self.starts.get(target)
                # A jump inside the function is a branch; any other is a tail call.
                if op == "j" and block.address <= target < block.address + f["size"]:
                    continue
                sites[offset, matches.R_MIPS_26] = target
                calls = f["calls" if op == "jal" else "tail_calls"]
                calls.append(callee or arg)
                if callee:
                    inverse = self.functions[callee]["called_by" if op == "jal" else "tail_called_by"]
                    if not inverse or inverse[-1] != name:
                        inverse.append(name)
                else:
                    self.findings.append(finding("call_nonstart", addr, name,
                                                 f"{arg} at {hexaddr(target)} has no function start"))
                continue
            if op in ("jalr", "jr"):
                if not re.fullmatch(r"(?:\$\w+,\s*)?\$\w+" if op == "jalr" else r"\$\w+", arg):
                    raise ValueError(f"{row.where}: invalid {op} operands {arg}")
                if op == "jalr":
                    f["indirect_calls"] += 1
                elif arg not in ("$ra", "$31"):
                    f["indirect_jumps"] += 1
                    table = tables.pop() if tables else None
                    f["jump_sites"].append(dict(address=hexaddr(addr), table=table))
                    if not table:
                        self.findings.append(finding("unmatched_jump", addr, name,
                                                     f"jr {arg} without a preceding jump table"))
                continue

            rel = RELOCATION.search(arg)
            if not rel or arg.count("%") != 1 or rel[1] not in ("hi", "lo", "gp_rel", "got"):
                raise ValueError(f"{row.where}: unknown relocation in {op} {arg}")
            if not re.fullmatch(r"(?:\$\w+,\s*)+%(?:\(\$\w+\))?", RELOCATION.sub("%", arg)):
                raise ValueError(f"{row.where}: invalid relocation operands {arg}")
            symbol, addend = expression(rel[2], row.where)
            target = lookup(self.symbols, symbol, row.where) + addend
            if rel[1] == "hi":
                highs.append((symbol, addend, row))
                continue
            if rel[1] == "lo":
                lows.add((symbol, addend))
                sites[offset, matches.R_MIPS_LO16] = target
            access = next((k for k, ops in ACCESS.items() if op in ops), None)
            if not access:
                raise ValueError(f"{row.where}: unlisted mnemonic {op} with %{rel[1]}")
            self.access_sites[addr] = (access, target)
            section = self.section(target)
            if section is None:
                base, displacement = symbol, addend
                self.findings.append(finding("outside_sections", addr, name,
                                             f"{rel[2]} at {hexaddr(target)}"))
            else:
                base, displacement = self.containing(target, section)
                if section == ".text":
                    if displacement:
                        self.findings.append(finding("inside_function", addr, name,
                                                     f"{base}+{displacement:#x} at {hexaddr(target)}"))
                    elif name not in self.functions[base]["address_taken_by"]:
                        self.functions[base]["address_taken_by"].append(name)
                else:
                    uses[base, access] += 1
                    if self.data[base]["kind"] == "jump_table":
                        tables.append(base)
                        f["jump_tables"].append(base)
            refs[section, target, base, displacement, access] += 1

        for symbol, addend, row in highs:
            if (symbol, addend) not in lows:
                self.findings.append(finding("unpaired_hi", row.address, name, row.arg))
        for key in ("calls", "tail_calls", "jump_tables"):
            f[key] = sorted(set(f[key]))
        for (base, access), count in sorted(uses.items()):
            self.data[base]["referenced_by"].append(dict(function=name, access=access, count=count))
        for key, count in sorted(refs.items(), key=lambda item: (item[0][0] or "", *item[0][1:])):
            section, target, base, displacement, access = key
            address = hexaddr(target)
            f["references"].append(dict(symbol=base, offset=displacement, address=address,
                                        section=section, access=access, count=count))
            if section in DATA:
                for entry in self.data[base].get("entries", []):
                    if "text" in entry and entry["address"] == address and entry not in f["strings"]:
                        f["strings"].append(entry)

    def check_tables(self):
        for name, d in self.data.items():
            if d["kind"] != "jump_table":
                continue
            owners = sorted({use["function"] for use in d["referenced_by"]})
            d["owner"] = owners[0] if len(owners) == 1 else None
            if not d["owner"]:
                self.findings.append(finding("table_owners", self.symbols[name], name,
                                             "owners: " + (", ".join(owners) or "none")))
            for owner in owners:
                start = self.symbols[owner]
                for entry in d["entries"]:
                    target = self.symbols[entry["symbol"]]
                    if not start <= target < start + self.functions[owner]["size"]:
                        self.findings.append(finding("table_target", target, name,
                                                     f"{entry['symbol']} outside {owner}"))

    def compare(self, unit, definitions):
        differences = []
        kinds = {matches.R_MIPS_26: "R_MIPS_26", matches.R_MIPS_LO16: "R_MIPS_LO16",
                 matches.R_MIPS_32: "R_MIPS_32"}

        def compare_sites(name, block, base, expected, types):
            actual = {(rel.offset, rel.type): target for rel, _, target in
                      matches.resolved_targets(block, base, unit, definitions) if rel.type in types}
            for site in sorted(expected.keys() | actual.keys()):
                if expected.get(site) != actual.get(site):
                    offset, kind = site
                    left = hexaddr(expected[site]) if site in expected else "missing"
                    right = hexaddr(actual[site]) if site in actual else "missing"
                    differences.append(f"{name}+{offset:#x} {kinds[kind]}: map {left}, object {right}")

        for name, function in unit.functions.items():
            addr = matches.definition(name, definitions).address
            if self.starts.get(addr) != name:
                raise ValueError(f"{name} at {hexaddr(addr)} absent from map")
            compare_sites(name, function, addr, self.sites[name], (matches.R_MIPS_26, matches.R_MIPS_LO16))
        for key, data in unit.data.items():
            seg = unit.segments[key]
            expected = {(addr - seg.address, matches.R_MIPS_32): target
                        for addr, target in self.data_sites.items() if seg.address <= addr < seg.end}
            compare_sites(key, data, seg.address, expected, (matches.R_MIPS_32,))
        return differences


def block_text(name, item):
    if "kind" in item:
        description = f"{item['section']} {item['kind']}"
    else:
        description = f"{item['region'] or 'unclassified'} {item['file']}"
        if item["decompiled"]:
            description += " decompiled"
    lines = [f"{name} {item['address']} size {item['size']:#x} {description}"]
    if "calls" in item:
        lines.append(f"  indirect calls {item['indirect_calls']}, jumps {item['indirect_jumps']}")
    for key in ("calls", "tail_calls", "called_by", "tail_called_by", "address_taken_by",
                "pointed_to_by", "points_to", "jump_tables"):
        if item.get(key):
            lines.append(f"  {key} " + " ".join(item[key]))
    for jump in item.get("jump_sites", []):
        lines.append(f"  jr {jump['address']} {jump['table'] or 'unknown'}")
    for ptr in item.get("pointers", []):
        lines.append(f"  pointer {ptr['address']} {ptr['symbol']} -> {ptr['target']}")
    for ref in item.get("references", []):
        addend = f"{ref['offset']:+#x}" if ref["offset"] else ""
        lines.append(f"  {ref['section'] or 'outside'} {ref['address']} {ref['symbol']}{addend}"
                     f" {ref['access']} x{ref['count']}")
    for ref in item.get("referenced_by", []):
        lines.append(f"  referenced_by {ref['function']} {ref['access']} x{ref['count']}")
    for v in item.get("vtables", []):
        lines.append(f"  vtable {v['table']} slot {v['slot']}")
    if "owner" in item:
        lines.append(f"  owner {item['owner'] or 'unknown'}, padding {item['padding']:#x}")
    if item.get("kind") == "vtable":
        lines.append(f"  interior_null {item['interior_null']} adjusted {item['adjusted']}")
    for entry in item.get("entries", item.get("strings", [])):
        if "text" in entry:
            lines.append(f"  string {entry['address']} {json.dumps(entry['text'])}")
        elif "slot" in entry:
            lines.append(f"  slot {entry['slot']} delta {entry['delta']} index {entry['index']}"
                         f" {entry['function'] or 'null'}")
        else:
            lines.append(f"  target {entry['address']} {entry['symbol']}")
    return "\n".join(lines) + "\n"


def show(mapping, query):
    if re.fullmatch(r"0[xX][0-9a-fA-F]+", query):
        name = mapping.labels.get(int(query, 16))
    else:
        name = query
    record = mapping.functions.get(name) or mapping.data.get(name)
    if not record:
        raise ValueError(f"no function or data label at {query}")
    return block_text(name, record)


def findings_text(findings):
    return "".join("{kind} {address} {symbol}: {detail}\n".format(**f) for f in findings)


def render(mapping, sha1):
    result = dict(executable=sha1, functions=mapping.functions, data=mapping.data,
                  findings=mapping.findings)
    files = {"refmap.json": json.dumps(result, allow_nan=False, separators=(",", ":")) + "\n",
             "findings.txt": findings_text(mapping.findings)}
    for key in ("functions", "data"):
        files[key + ".txt"] = "\n".join(block_text(n, v) for n, v in result[key].items())
    return files


def counts(items):
    by_kind = Counter(item["kind"] for item in items)
    return ", ".join(f"{k} {v}" for k, v in sorted(by_kind.items())) or "none"


def add_link_symbols(symbols, config):
    """Return the symbols with those that ld gets from files of their own."""
    definitions = symbols.copy()
    for file in LINK_SYMBOLS:
        for name, entry in hf.definitions(config / file).items():
            if name in definitions and definitions[name].address != entry.address:
                raise ValueError(f"{file}: conflicting address for {name}")
            definitions[name] = entry
    return definitions


def load(*, instructions=None):
    """Build the map, optionally retaining the complete instruction streams."""
    elf, sha1 = hf.original_elf()
    sections, alignments = {}, {}
    for key in SECTIONS:
        s = elf.section(key)
        sections[key] = range(s.address, s.address + s.size)
        alignments[key] = s.align
    try:
        records = hf.load_manifest()
        layout, _ = hf.load_layout(records, elf, ROOT)
        text = sections[".text"]
        hf.validate(list(records.values()), text.start, text.stop)
    except ValueError as error:
        raise ValueError(f"{error}, {RERUN}") from error
    regions = tomllib.loads((hf.CONFIG / "regions.toml").read_text(encoding="utf-8"))
    symbols = hf.definitions()
    definitions = add_link_symbols(symbols, hf.CONFIG)
    asm = ROOT / "asm"
    blocks = []
    for path in sorted(asm.rglob("*.s")):
        with path.open(encoding="utf-8") as lines:
            blocks.extend(parse(path.relative_to(asm).as_posix(), lines, instructions=instructions))
    mapping = Map(select_data(blocks, layout), sections, alignments, records, regions, definitions)
    mapping.text = elf.section(".text")
    return mapping, sha1, layout, symbols


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--show", metavar="NAME_OR_0xADDRESS", help="print one block")
    mode.add_argument("--objects", action="store_true", help="compare against build/src objects")
    parser.add_argument("--verbose", action="store_true", help="list findings")
    args = parser.parse_args(argv)
    start = time.monotonic()
    try:
        mapping, sha1, layout, symbols = load()
        if args.show is not None:
            print(show(mapping, args.show), end="")
            return 0
        problems = []
        extra = ""
        if args.objects:
            config = tomllib.loads((hf.CONFIG / "toolchain.toml").read_text(encoding="utf-8"))
            markers = {m["name"] for m in config["game_compiler"]["text_markers"] if m["why"].strip()}
            checked = set()
            for source in unit_layout.sources(ROOT):
                path = ROOT / f"build/{source}.o"
                try:
                    unit = matches.Unit(elf32.Elf(path.read_bytes()), markers)
                    name = source.relative_to("src").with_suffix("").as_posix()
                    unit = unit_pieces.bind(unit, name, layout.units.get(name, {}), symbols, ROOT)
                    problems.extend(f"{path}: {problem}" for problem in mapping.compare(unit, symbols))
                    checked.update(unit.functions)
                except ValueError as error:
                    raise ValueError(f"{path}: {error}") from error
            if not checked:
                raise ValueError("no compiled functions in build/src/*.cpp.o, run make")
            for name, f in mapping.functions.items():
                if f["decompiled"] and name not in checked:
                    problems.append(f"{name}: missing from build/src objects")
            for problem in problems:
                print(problem)
            extra = f"{len(checked)} object functions, {len(problems)} differences, "
        else:
            folder = ROOT / "build/refmap"
            folder.mkdir(parents=True, exist_ok=True)
            for name, content in render(mapping, sha1).items():
                (folder / name).write_bytes(content.encode("utf-8"))
        if args.verbose:
            print(findings_text(mapping.findings), end="")
        refs = sum(r["count"] for f in mapping.functions.values() for r in f["references"])
        print(f"{len(mapping.functions)} functions, {len(mapping.data)} data labels "
              f"({counts(mapping.data.values())}), {refs} references, "
              f"{len(mapping.findings)} findings ({counts(mapping.findings)}), "
              f"{extra}{time.monotonic() - start:.2f}s")
        return int(bool(problems))
    except (OSError, ValueError) as error:
        print(f"refmap: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
