#!/usr/bin/env python3
"""Place a partial SN translation unit and write its relocatable linker inputs."""
import argparse
from bisect import bisect_right
from collections import defaultdict
from copy import copy
from dataclasses import dataclass, field, replace
import json
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import elf32
import elf_writer
import hash_functions as hf
import matches as m
import unit_layout as layout

CONSTANTS = Path("config/constants.toml")
HEADER = "# Written by tools/unit_pieces.py from the disc. Never edit by hand.\n"
SECTIONS = {".text": elf_writer.TEXT, ".rodata": elf_writer.RODATA, ".data": elf_writer.DATA,
            ".bss": elf_writer.BSS}


@dataclass
class Item:
    section: str
    symbol: elf32.Symbol
    part: m.Function
    address: int | None = None
    users: list = field(default_factory=list)

    def padded(self, code, size):
        try:
            return m.pad(code, size, self.address)
        except ValueError as error:
            raise ValueError(f"{self.name}: {error}") from error

    @property
    def name(self):
        return self.symbol.name

    @property
    def offset(self):
        return self.symbol.value

    @property
    def first(self):
        return self.users[0][0] if self.users else ""

    @property
    def exported(self):
        return self.section == ".text" or self.symbol.binding != elf32.STB_LOCAL

    def label(self, symbols):
        if self.exported or self.address is None:
            return self.name
        for name, entry in symbols.items():
            if not entry.function and entry.address == self.address:
                return name
        prefix = "jtbl" if re.fullmatch(r"\$L\d+", self.name) else "D"
        return f"{prefix}_{self.address:08X}"


def alignment(address, maximum=m.DATA_ALIGNMENT):
    return min(address & -address or maximum, maximum)


def constants(unit, key):
    """Only -L labels and objects delimit constants. Relocations miss unused literals."""
    section = unit.obj.section(key)
    if section.align > m.DATA_ALIGNMENT or section.align & (section.align - 1):
        raise ValueError(f"{key}: unsupported alignment {section.align}")
    labels = sorted((s for s in unit.obj.symbols if s.section == section.index
                     and s.type != elf32.STT_SECTION), key=lambda s: s.value)
    if not labels or labels[0].value:
        raise ValueError(f"{key}: missing first constant label (use -Wa,-L)")
    block = unit.data[key]
    rels = {r.offset: r for r in block.relocations}
    for i, sym in enumerate(labels):
        start = sym.value
        limit = labels[i+1].value if i+1 < len(labels) else section.size
        end = start + sym.size if sym.size else limit
        local = sym.type == elf32.STT_NOTYPE and sym.binding == elf32.STB_LOCAL
        sized = sym.type == elf32.STT_OBJECT or (local and key == ".bss")
        literal = local and key != ".bss" and not sym.size and re.fullmatch(r"\$LC?\d+", sym.name)
        if not (sized and sym.name and sym.size or literal):
            raise ValueError(f"{key}: unsupported constant label {sym.name}")
        if not start < end <= limit <= section.size:
            raise ValueError(f"{sym.name}: invalid or overlapping constant")
        if any(block.code[end:limit]) or limit - end >= alignment(limit):
            raise ValueError(f"{sym.name}: invalid object padding in {key}")
        offsets = range(start, end - hf.WORD + 1, hf.WORD)
        owned = tuple(replace(rels.pop(off), offset=off-start) for off in offsets if off in rels)
        yield Item(key, sym, m.Function(block.code[start:end], owned))
    if rels:
        raise ValueError(f"{key}+{min(rels):#x}: relocation outside constants")


def original_bytes(elf, item, size):
    sec = elf.section(item.section)
    off = item.address - sec.address
    if off < 0 or off + size > sec.size:
        raise ValueError(f"{item.name}: outside original {item.section} at {item.address:#x}")
    return sec.data[off:off+size]


class Plan:
    """Keep input offsets separate from original addresses until every target is known."""
    def __init__(self, unit, cut, symbols):
        self.unit = unit
        self.cut = cut
        self.symbols = symbols
        self.sections = {}
        self.functions = {}
        self.dropped = {}
        self.constants = []
        self.references = []
        text = unit.obj.section(".text")
        funcs = {s.name: s for s in unit.obj.symbols if s.section == text.index
                 and s.type == elf32.STT_FUNC}
        previous = None
        cursor = 0
        for name, part in unit.functions.items():
            start = funcs[name].value
            if start - cursor >= m.ALIGNMENT or start % m.ALIGNMENT:
                raise ValueError(f"{name}: invalid text alignment or gap")
            cursor = start + len(part.code)
            if name in cut.dropped:
                if name in symbols:
                    raise ValueError(f"{name}: dropped in {layout.UNITS}, but has an address "
                                     "in config/symbol_addrs.txt")
                self.dropped[name] = Item(".text", funcs[name], part)
                continue
            addr = m.definition(name, symbols).address
            if addr % m.ALIGNMENT:
                raise ValueError(f"{name}: invalid text alignment")
            if addr not in cut.region or addr >= cut.stub or addr == cut.initialiser:
                raise ValueError(f"{name}: outside ordinary and inline ranges of {cut.name}")
            if previous and addr < cut.initialiser and previous.address >= addr:
                raise ValueError(f"{name}: out of order after {previous.name} (ordinary before inline)")
            previous = Item(".text", funcs[name], part, addr)
            self.functions[name] = previous
        if text.size - cursor >= m.ALIGNMENT:
            raise ValueError(f"{cut.name}: excess trailing .text padding at {cursor:#x}")
        self.index(".text", [*self.functions.values(), *self.dropped.values()])
        for key in unit.data:
            items = list(constants(unit, key))
            self.index(key, items)
            for item in items:
                if item.exported:
                    entry = symbols.get(item.name)
                    if not entry or entry.function:
                        raise ValueError(f"{item.name}: add data address to config/symbol_addrs.txt")
                    item.address = entry.address
                self.constants.append(item)
        for source in [*self.functions.values(), *self.dropped.values(), *self.constants]:
            for rel in source.part.relocations:
                if rel.addend is not None:
                    raise ValueError(f"{source.name}: expected REL, got RELA")
                target, delta = self.target(rel) if rel.section is not None else (None, 0)
                name = target.name if target else rel.name
                if name in self.dropped:
                    raise ValueError(f"{name}: dropped in {layout.UNITS}, but {source.name} refers to it")
                # The game holds neither a dropped function nor its references.
                if target is None or source.name in self.dropped:
                    continue
                if target.section != ".text":
                    if source.section == ".text":
                        target.users.append((source.name, rel.offset))
                    self.references.append((source, rel, target, delta))

        for item in self.constants:
            if item.section == ".bss" and not item.users:
                raise ValueError(f"{item.name}: unreferenced .bss item has no disc bytes "
                                 "to verify its address")

    def index(self, key, items):
        by_offset = {item.offset: item for item in sorted(items, key=lambda x: x.offset)}
        self.sections[key] = list(by_offset), by_offset

    def target(self, rel):
        offset = rel.value + rel.delta
        starts, items = self.sections.get(rel.section, ([], {}))
        i = bisect_right(starts, offset)
        if not i:
            raise ValueError(f"{rel.section}+{offset:#x} outside compiled items")
        item = items[starts[i-1]]
        delta = offset - item.offset
        if delta >= len(item.part.code) or (rel.type == m.R_MIPS_26 and delta):
            raise ValueError(f"{rel.section}+{offset:#x}: invalid target in or after {item.name}")
        return item, delta

    def rows(self):
        return [{"address": c.address, "first": c.first} for c in self.constants if not c.exported]

    def recorded(self, rows):
        local = [c for c in self.constants if not c.exported]
        if not isinstance(rows, list) or len(rows) != len(local):
            raise ValueError(f"{self.cut.name}: expected {len(local)} constants in {CONSTANTS}")
        for item, row in zip(local, rows):
            if (not isinstance(row, dict) or set(row) != {"address", "first"}
                    or type(row["address"]) != int or row["first"] != item.first):
                raise ValueError(f"{item.name}: expected address and first user '{item.first}' in {CONSTANTS}")
            item.address = row["address"]

    def derive(self, elf):
        # Pair on input offsets. The two halves can be in different functions.
        words = {}
        for item in self.functions.values():
            size = self.symbols[item.name].size
            code = item.padded(item.part.code, size)
            original = original_bytes(elf, item, size)
            rels = item.part.relocations
            if m.masked(original, rels) != m.masked(code, rels):
                raise ValueError(f"{item.name}: differs outside relocated fields")
            for r in rels:
                words[item.offset+r.offset] = m.U32.unpack_from(original, r.offset)[0]

        def assign(item, addr):
            if item.address is not None and item.address != addr:
                raise ValueError(f"{item.name}: inconsistent targets {item.address:#x} and {addr:#x}")
            item.address = addr

        pending = self.references.copy()
        referenced = {(target.section, target.offset) for _, _, target, _ in pending}
        while pending or any(c.address is None for c in self.constants):
            before = len(pending), sum(c.address is None for c in self.constants)
            remaining = []
            for source, rel, target, delta in pending:
                if source.address is None:
                    remaining.append((source, rel, target, delta))
                    continue
                if source.section != ".text":
                    raw = original_bytes(elf, source, len(source.part.code))
                    address, = m.U32.unpack_from(raw, rel.offset)
                else:
                    word = words[source.offset+rel.offset]
                    if rel.type == m.R_MIPS_32:
                        address = word
                    elif rel.type in (m.R_MIPS_HI16, m.R_MIPS_LO16) and rel.partner is not None:
                        other = words[rel.partner]
                        hi, lo = (word, other) if rel.type == m.R_MIPS_HI16 else (other, word)
                        address = ((hi << 16) + m.signed_low(lo)) & m.WORD_MASK
                    else:
                        raise ValueError(f"{source.name}: cannot derive {target.name} without a pair")
                assign(target, address - delta)
            pending = remaining
            prev = None
            for item in self.constants:
                if (item.address is None and (item.section, item.offset) not in referenced
                        and prev and prev.section == item.section and prev.address is not None):
                    end = prev.address + len(prev.part.code)
                    maximum = m.ALIGNMENT if string_bytes(item) else m.DATA_ALIGNMENT
                    align = alignment(item.offset, min(maximum, self.unit.alignments[item.section] or 1))
                    assign(item, end + (-end % align))
                prev = item
            if before == (len(pending), sum(c.address is None for c in self.constants)):
                missing = next(c for c in self.constants if c.address is None)
                raise ValueError(f"{missing.name}: cannot derive address from references or predecessor")

    def rewrite(self, item):
        data = bytearray(item.part.code)
        relocs = []
        for r in item.part.relocations:
            if r.section is not None:
                target, delta = self.target(r)
                r = m.Fixup(r.offset, r.type, target.label(self.symbols), None, None, delta=delta)
                m.patch(data, r, delta)
            relocs.append(r)
        return m.Function(bytes(data), tuple(relocs))

    def place(self):
        placed = copy(self.unit)
        placed.functions = {}
        placed.segments = {}
        placed.data = {}
        placed.addresses = {}
        placed.pieces = {}
        placed.dropped = self.dropped.keys()
        groups = defaultdict(list)
        previous = {}
        for item in [*self.functions.values(), *self.constants]:
            addr = item.address
            if item.section in (".data", ".bss"):
                prev = previous.get(item.section)
                if prev and addr <= prev.address:
                    raise ValueError(f"{item.name}: out of order after {prev.name} in {item.section}")
                previous[item.section] = item
            seg = next((s for s in self.cut.segments if s.section == item.section
                        and s.address <= addr < s.end), None)
            if not seg:
                kind = "cpp" if item.section == ".text" else item.section
                if not self.cut.segments:
                    raise ValueError(f"{item.name}: no ranges for {self.cut.name}")
                delta = self.cut.segments[0].address - self.cut.segments[0].offset
                name = f"{self.cut.name}/{addr:08X}"
                if kind == ".bss":
                    row = f"{{ type: .bss, vram: {addr:#x}, name: {name} }}"
                else:
                    row = f"[{addr-delta:#x}, {kind}, {name}]"
                raise ValueError(f"{item.name} outside {self.cut.name} ranges: add {row}")
            groups[seg].append(item)
            if item.section == ".text":
                placed.functions[item.name] = self.rewrite(item)
            else:
                name = item.label(self.symbols)
                if name in placed.addresses:
                    raise ValueError(f"{item.name}: overlapping or duplicate constant {name}")
                placed.addresses[name] = addr
        for seg in self.cut.segments:
            items = sorted(groups[seg], key=lambda x: x.address)
            piece = self.combine(seg, items)
            placed.pieces[seg] = piece, items
            if seg.section != ".text":
                placed.segments[seg.name] = seg
                placed.data[seg.name] = piece
        return placed

    def combine(self, seg, items):
        if not items or items[0].address != seg.address:
            raise ValueError(f"{seg.name}: uncovered range at {seg.address:#x}")
        data = bytearray()
        relocs = []
        for i, item in enumerate(items):
            part = self.rewrite(item)
            end = items[i+1].address if i+1 < len(items) else seg.end
            size = end - item.address
            if size <= 0:
                raise ValueError(f"{item.name}: overlap at {item.address:#x}")
            if seg.section == ".text":
                if size != self.symbols[item.name].size:
                    raise ValueError(f"{item.name}: overlap or uncovered text in {seg.name}")
                code = item.padded(part.code, size)
            else:
                code = part.code
                gap = size - len(code)
                if gap < 0:
                    # Unsized labels include the following input alignment zeros.
                    limit = item.offset + len(code)
                    if (item.symbol.size or limit not in self.sections[item.section][1]
                            or -gap >= alignment(limit) or any(code[size:])
                            or len(string_bytes(item) or b"") > size
                            or any(r.offset + hf.WORD > size for r in part.relocations)):
                        raise ValueError(f"{item.name}: overlap or nonzero bytes beyond {end:#x}")
                    code = code[:size]
                elif gap >= alignment(end):
                    raise ValueError(f"{item.name}: uncovered data to {end:#x}")
                else:
                    code += bytes(gap)
            relocs.extend(replace(r, offset=r.offset+len(data)) for r in part.relocations)
            data.extend(code)
        return m.Function(bytes(data), tuple(relocs))

    def verified(self, elf):
        self.derive(elf)
        placed = self.place()
        for seg, (part, items) in placed.pieces.items():
            actual = m.relocate(part, seg.address, placed, self.symbols)
            original = original_bytes(elf, items[0], len(actual))
            if actual != original:
                off = next(i for i, (a, b) in enumerate(zip(actual, original)) if a != b)
                item = next(c for c in reversed(items) if c.address <= seg.address+off)
                raise ValueError(f"{item.name}: differs from disc at {seg.address+off:#x}")
        self.absent(elf, placed)
        return placed

    def absent(self, elf, placed):
        """Refuse to drop a function whose exact code is in the original."""
        text = elf.section(".text")
        for name, item in self.dropped.items():
            # No relocation is PC-relative, so the code is the same at any address.
            code = m.relocate(self.rewrite(item), text.address, placed, self.symbols)
            offset = text.data.find(code)
            while offset >= 0 and offset % m.ALIGNMENT:
                offset = text.data.find(code, offset + 1)
            if offset >= 0:
                raise ValueError(f"{name}: dropped in {layout.UNITS}, but the original has it "
                                 f"at {text.address+offset:#x}")

    def near(self, normal, allocate=None):
        """A near compile can insert constants before any recorded one.

        Follow surviving users, never indices or the unstable $LC numbers.
        Unresolved labels remain explicit for the match check. Behaviour
        supplies an allocator so every load has actual backing storage.
        """
        for name in self.functions.keys() - normal.functions.keys():
            entry = self.symbols[name]
            if not any(s.address <= entry.address and entry.address + entry.size <= s.end
                       for s in self.cut.assembly):
                raise ValueError(f"{name}: near miss must stay in an asm range")
        known = {}
        for _, items in normal.pieces.values():
            for item in items:
                for site in item.users:
                    known[site] = item
        result = copy(self.unit)
        result.data = {}
        result.segments = {}
        result.addresses = {}
        result.unknown = set()
        result.dropped = self.dropped.keys()
        for item in self.constants:
            if not item.exported:
                for site in item.users:
                    old = known.get(site)
                    if old and old.section == item.section and same_constant(item, old):
                        item.address = old.address
                        break
            if item.address is None and allocate:
                item.address = allocate(item)
            label = item.label(self.symbols)
            if item.address is None:
                result.unknown.add(label)
                result.addresses[label] = 0  # masked fields only
            else:
                result.addresses[label] = item.address
        result.functions = {name: self.rewrite(item) for name, item in self.functions.items()}
        for item in self.constants:
            if item.address is not None:
                label = item.label(self.symbols)
                if label in result.data:
                    raise ValueError(f"{item.name}: overlapping near-miss constant {label}")
                part = self.rewrite(item)
                literal = string_bytes(item)
                if literal:
                    part = replace(part, code=literal)
                result.data[label] = part
                result.segments[label] = layout.Segment(0, item.address, item.address+len(part.code),
                                                        item.section, label)
        return result


def string_bytes(item):
    """Return a string literal. Only ASCII counts, which rules out most floats that look like one."""
    if (item.section == ".rodata" and item.name.startswith("$LC")
            and not item.part.relocations and item.part.code.endswith(b"\0")):
        value = item.part.code.rstrip(b"\0")
        if value and value.isascii() and b"\0" not in value:
            return value + b"\0"
    return None


def same_constant(left, right):
    literal = string_bytes(left)
    return left.part == right.part or (literal is not None and literal == string_bytes(right))


def ordered(relocs):
    """List the rewritten relocations of one output piece as GNU as would.

    GNU as assembles objdiff's target for the same code. objdiff reads a HI16's
    addend only from the entry after it, so both lists need the same order. By
    offset, a HI16 directly before a matching low stays. The others move, the
    last one first, to the last matching low without a matching HI16 directly
    before it. If every low has one, they join the first.
    """
    relocs = sorted(relocs, key=lambda r: r.offset)
    keys = [(r.name, r.delta & m.HALF_MASK) if r.type in (m.R_MIPS_HI16, m.R_MIPS_LO16) else None
            for r in relocs]
    lows = defaultdict(list)
    for i, r in enumerate(relocs):
        if r.type == m.R_MIPS_LO16:
            lows[keys[i]].append(i)
    count = len(relocs)
    # A linked list, closed by the extra entry at the end.
    after = [*range(1, count + 1), 0]
    before = [count, *range(count)]

    def pair(i, j):
        return (count not in (i, j) and keys[i] is not None and keys[i] == keys[j]
                and relocs[i].type == m.R_MIPS_HI16 and relocs[j].type == m.R_MIPS_LO16)

    for i in reversed(range(count)):
        if relocs[i].type != m.R_MIPS_HI16 or pair(i, i + 1) or pair(i, after[i]):
            continue
        if not lows[keys[i]]:
            raise ValueError(f"{relocs[i].name}: no matching LO16 in piece")
        low = next((j for j in reversed(lows[keys[i]]) if not pair(before[j], j)), lows[keys[i]][0])
        after[before[i]], before[after[i]] = after[i], before[i]
        before[i], after[i] = before[low], low
        after[before[low]] = before[low] = i
    i = after[count]
    while i != count:
        yield relocs[i]
        i = after[i]


def object_file(placed, seg, symbols):
    part, items = placed.pieces[seg]
    table = []
    indices = {}
    for item in items:
        name = item.label(symbols)
        binding = item.symbol.binding or elf32.STB_GLOBAL
        table.append((name, item.address - seg.address, item.symbol.size, item.symbol.type,
                      binding, SECTIONS[seg.section]))
        indices[name] = len(table)
    rels = []
    for r in ordered(part.relocations):
        if r.name not in indices:
            table.append((r.name, 0, 0, elf32.STT_NOTYPE, elf32.STB_GLOBAL, elf32.SHN_UNDEF))
            indices[r.name] = len(table)
        rels.append((r.offset, indices[r.name], r.type))
    options = dict(flags=placed.obj.flags, text_align=1, data_align=1)
    if seg.section == ".text":
        options.update(text_align=alignment(seg.address, m.ALIGNMENT))
        return elf_writer.object_file(part.code, table, rels, **options)
    key = seg.section[1:]
    options.update({key: part.code, key+"_rel": rels, "data_align": alignment(seg.address)})
    return elf_writer.object_file(b"", table, **options)


def bind(unit, name, spec, symbols, root=ROOT):
    if not isinstance(spec, layout.Cut):
        unit.bind(name, spec)
        return unit
    plan = Plan(unit, spec, symbols)
    config = tomllib.loads((root / CONSTANTS).read_text(encoding="utf-8"))
    plan.recorded(config.get(name))
    return plan.place()


def render(records):
    lines = [HEADER]
    for name, rows in records.items():
        lines.append(f'\n{json.dumps(name)} = [\n')
        for row in rows:
            lines.append(f'    {{ address = {row["address"]:#010x}, first = {json.dumps(row["first"])} }},\n')
        lines.append("]\n")
    return "".join(lines).encode()


def main(argv=None):
    import check_matches as cm
    import setup_toolchain

    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", action="store_true")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--cut", metavar="UNIT", help="cut the raw object built by make")
    mode.add_argument("--fixtures", action="store_true")
    args = parser.parse_args(argv)
    try:
        config = setup_toolchain.load()
        if args.fixtures:
            from unit_fixture import exercise
            exercise(cm.Compiler(config, cm.Warnings([])))
            return 0
        elf = hf.original_elf()[0]
        specs = layout.read(ROOT, elf=elf).units
        sources = layout.sources(ROOT)
        symbols = hf.definitions()
        if args.cut:
            spec = specs[args.cut]
            if not isinstance(spec, layout.Cut):
                raise ValueError(f"{args.cut}: expected a cut unit")
            markers = {row["name"] for row in config["game_compiler"]["text_markers"] if row["why"].strip()}
            raw = ROOT / f"build/src/{spec.name}.cpp.o"
            unit = m.Unit(elf32.Elf(raw.read_bytes()), markers)
            placed = bind(unit, spec.name, spec, symbols)
            outputs = {ROOT / path: object_file(placed, seg, symbols)
                       for seg, path in zip(spec.segments, spec.objects(), strict=True)}
            for path, data in outputs.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            print(f"{spec.name}: {len(outputs)} pieces")
        else:
            warnings = setup_toolchain.load(ROOT / "config/compiler_warnings.toml")
            compiler = cm.Compiler(config, cm.Warnings(warnings.get("allow", [])))
            records = {}
            for name, spec in specs.items():
                if isinstance(spec, layout.Cut):
                    source = Path(f"src/{name}.cpp")
                    if source not in sources:
                        raise ValueError(f"{source}: not a translation unit")
                    unit, _ = compiler.compile(source, "build")
                    plan = Plan(unit, spec, symbols)
                    plan.verified(elf)
                    records[name] = plan.rows()
            path = ROOT / CONSTANTS
            content = render(records)
            if args.write:
                path.write_bytes(content)
            elif path.read_bytes() != content:
                raise ValueError(f"{CONSTANTS}: differs from disc and compiled units")
            print(f"{len(records)} cut units, {sum(map(len, records.values()))} constants, 0 problems")
        return 0
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(error)
        return 1


if __name__ == "__main__":
    sys.exit(main())
