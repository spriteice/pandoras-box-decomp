"""Extract, relocate and compare functions and data from SN objects."""
from bisect import bisect_right
from dataclasses import dataclass, replace
import hashlib
import re
from struct import Struct

import elf32
import unit_layout
from hash_functions import WORD

R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 2, 4, 5, 6
PLACEHOLDER = re.compile(r"(?:func|D|B|jtbl|handler)_([0-9a-fA-F]{8})")
ALIGNMENT = 8
# Maximum sh_addralign measured on SN 2.95.3-136 data inputs (switch tables).
DATA_ALIGNMENT = 16
U32 = Struct("<I")
WORD_MASK = (1 << 32) - 1
JUMP_SIGN = 1 << 25
JUMP_MASK = (JUMP_SIGN << 1) - 1
HALF_MASK = (1 << 16) - 1
SIGN = 1 << 15


@dataclass(frozen=True)
class Fixup:
    offset: int
    type: int
    name: str
    section: str | None
    addend: int | None
    value: int = 0
    delta: int | None = None  # decoded REL addend
    partner: int | None = None  # HI/LO partner offset in the input section


@dataclass(frozen=True)
class Function:
    code: bytes
    relocations: tuple[Fixup, ...]


class Unit:
    def __init__(self, obj, markers):
        text = obj.section(".text")
        if obj.type != elf32.ET_REL or text.type != elf32.SHT_PROGBITS:
            raise ValueError("expected relocatable object with .text bytes")
        self.obj = obj
        self.addresses = {}
        self.unknown = set()
        self.segments = {}
        self.data = {}
        self.alignments = {}
        for s in obj.symbols:
            if (s.section == text.index and s.type == elf32.STT_FUNC
                    and s.name.startswith(("_GLOBAL_$I$", "__static_initialization_and_destruction_"))):
                raise ValueError(f"{s.name}: the shared initialiser can only match when all "
                                 "global objects are in source")
        for section in obj.sections:
            if section == text or not section.flags & elf32.SHF_ALLOC:
                continue
            if not section.size:
                if any(r.section == section.index for r in obj.relocations):
                    raise ValueError(f"relocation in empty {section.name}")
                continue
            expected = elf32.SHT_NOBITS if section.name == ".bss" else elf32.SHT_PROGBITS
            if section.name not in unit_layout.DATA or section.type != expected:
                raise ValueError(f"unsupported allocated section {section.name}")
            if section.name in self.data:
                raise ValueError(f"duplicate section {section.name}")
            relocs = relocation_table(obj, section)
            if section.name == ".bss" and relocs:
                raise ValueError("relocation in .bss")
            for rel in relocs.values():
                if rel.type != R_MIPS_32:
                    raise ValueError(f"{section.name}+{rel.offset:#x}: expected R_MIPS_32, got {rel.type}")
            self.data[section.name] = Function(section.data, tuple(pair(section.data, relocs.values())))
            self.alignments[section.name] = section.align
        self.starts = {}
        self.functions = {}
        symbols = []
        for s in obj.symbols:
            if s.section == elf32.SHN_COMMON:
                raise ValueError(f"{s.name}: unsupported common storage (.bss), "
                                 "the shared initialiser needs all global objects in source")
            if s.section != text.index:
                if s.type == elf32.STT_FUNC and s.section != elf32.SHN_UNDEF:
                    raise ValueError(f"{s.name}: function outside .text")
                continue
            if s.type == elf32.STT_SECTION:
                if s.value or s.size:
                    raise ValueError("invalid .text section symbol")
                continue
            if (s.type == elf32.STT_NOTYPE and s.binding == elf32.STB_LOCAL
                    and not s.size and s.value <= text.size
                    and ((not s.value and s.name in markers)
                         or re.fullmatch(r"\$L(?:M|BB|BE|text|scope)?\d+", s.name))):
                continue
            if s.type != elf32.STT_FUNC or not s.size or not s.name:
                raise ValueError(f"{s.name}: expected named FUNC with nonzero size in .text")
            symbols.append(s)

        symbols.sort(key=lambda s: s.value)
        starts = [s.value for s in symbols]
        table = relocation_table(obj, text)
        relocations = {r.offset: r for r in pair(text.data, table.values(),
                                                 lambda offset: bisect_right(starts, offset))}
        cursor = 0
        for s in symbols:
            end = s.value + s.size
            if (s.name in self.functions or s.value < cursor or end > text.size
                    or s.value % WORD or s.size % WORD):
                raise ValueError(f"{s.name}: invalid, duplicate or overlapping function")
            if any(text.data[cursor:s.value]):
                raise ValueError(f"{s.name}: unclaimed code before function")
            owned = [relocations.pop(offset) for offset in range(s.value, end, WORD)
                     if offset in relocations]
            fixups = [replace(r, offset=r.offset - s.value) for r in owned]
            self.starts[s.value] = s.name
            self.functions[s.name] = Function(text.data[s.value:end], tuple(fixups))
            cursor = end
        if relocations or any(text.data[cursor:]):
            raise ValueError("unclaimed code or relocation in .text")

    def bind(self, name, segments):
        for key in self.data:
            if key not in segments:
                raise ValueError(f"add a {key} entry for {name} to {unit_layout.CONFIG}")
            align = self.alignments[key] or 1
            if align & (align - 1) or align > DATA_ALIGNMENT or segments[key].address % align:
                raise ValueError(f"{key}: invalid placement for alignment {align}")
        for key in segments.keys() - self.data.keys():
            raise ValueError(f"{key} configured for {name} but empty or missing")
        self.segments = segments


def relocation_table(obj, section):
    table = {}
    text = obj.section(".text").index
    for r in obj.relocations:
        if r.section != section.index:
            continue
        if r.offset % WORD or r.offset + WORD > section.size or r.offset in table:
            raise ValueError(f"invalid or duplicate relocation at {section.name}+{r.offset:#x}")
        target = obj.symbols[r.symbol]
        key = None
        value = 0
        if target.type == elf32.STT_SECTION or target.section not in (elf32.SHN_UNDEF, text):
            if not 0 < target.section < len(obj.sections):
                raise ValueError(f"{section.name}: invalid section relocation")
            key = obj.sections[target.section].name
            if target.type == elf32.STT_SECTION and (target.value or target.size):
                raise ValueError(f"invalid {key} section symbol")
            value = target.value
        table[r.offset] = Fixup(r.offset, r.type, target.name, key, r.addend, value)
    return table


def definition(name, symbols):
    entry = symbols.get(name)
    if not entry or not entry.function or not entry.size:
        raise ValueError(f"add {name} with address, type:func and size:0x... to config/symbol_addrs.txt")
    return entry


def resolve(rel, addend, unit, symbols):
    if rel.section is not None:
        if rel.section in unit.segments:
            return unit.segments[rel.section].address + rel.value + addend
        if rel.section != ".text":
            raise ValueError(f"unsupported relocation against {rel.section}")
        if addend in unit.starts:
            return definition(unit.starts[addend], symbols).address
        if rel.type == R_MIPS_32:
            # The object can omit assembly functions. Its offsets need not
            # have the same spacing as the configured function addresses.
            for start, name in unit.starts.items():
                if start < addend < start + len(unit.functions[name].code):
                    return definition(name, symbols).address + addend - start
            raise ValueError(f".text+{addend:#x} outside compiled functions")
        raise ValueError(f".text+{addend:#x} is not a function start")
    if rel.name in unit.addresses:
        return unit.addresses[rel.name] + addend
    if rel.name in symbols:
        return symbols[rel.name].address + addend
    match = PLACEHOLDER.fullmatch(rel.name)
    if match:
        return int(match[1], 16) + addend
    raise ValueError(f"unknown relocation symbol {rel.name}")


def pair(code, relocations, owner=lambda offset: None):
    """Decode REL fields in section table order before slicing the input.

    SN's assembler moves each HI16 in front of some LO16 for the same target,
    even one in another function, and leaves the LO16s in place. So the next
    LO16 completes a HI16, but the HI16 before a LO16 may belong to another
    constant. A LO16 takes the high half its own function loaded: the one for
    the same low half, else the only one for the symbol. The partner of a HI16
    is a LO16 of its own function with the same low half if there is one, because
    the linked game may lack the function that holds the other.
    owner(offset) names the function that holds a relocation.
    """
    result = []
    pending = {}
    highs = {}
    lows = []
    moved = []
    own = {}
    for rel in relocations:
        if rel.delta is not None:
            result.append(rel)
            continue
        word, = U32.unpack_from(code, rel.offset)
        key = (rel.name, rel.section, rel.value)
        if rel.type == R_MIPS_26:
            field = word & JUMP_MASK
            if rel.section is None and field & JUMP_SIGN:
                field -= JUMP_MASK + 1
            result.append(replace(rel, delta=field << 2))
        elif rel.type == R_MIPS_32:
            result.append(replace(rel, delta=word))
        elif rel.type == R_MIPS_HI16:
            pending.setdefault(key, []).append((rel, (word & HALF_MASK) << 16))
        elif rel.type == R_MIPS_LO16:
            low = signed_low(word)
            for fixup, high in pending.pop(key, []):
                holder = owner(fixup.offset), key
                highs.setdefault(holder, {}).setdefault((high, low), fixup.offset)
                if holder[0] != owner(rel.offset):
                    moved.append((len(result), (holder, low)))
                result.append(replace(fixup, delta=high + low, partner=rel.offset))
            lows.append((len(result), (owner(rel.offset), key), low))
            result.append(rel)
        else:
            raise ValueError(f"unsupported relocation type {rel.type}")
    if pending:
        raise ValueError("R_MIPS_HI16 without following R_MIPS_LO16 for the same symbol")
    for index, key, low in lows:
        rel = result[index]
        loaded = highs.get(key, {})
        same = {high: offset for (high, half), offset in loaded.items() if half == low}
        found = same or {high: offset for (high, _), offset in loaded.items()}
        if len(found) > 1:
            raise ValueError(f"R_MIPS_LO16 at {rel.offset:#x}: more than one high half "
                             f"for {rel.name or rel.section}")
        (high, partner), = found.items() or [(0, None)]
        result[index] = replace(rel, delta=high + low, partner=partner)
        own.setdefault((key, low), rel.offset)
    for index, key in moved:
        rel = result[index]
        result[index] = replace(rel, partner=own.get(key, rel.partner))
    return result


def signed_low(word):
    return (word & HALF_MASK) - ((word & SIGN) << 1)


def resolved_targets(function, address, unit, symbols):
    for rel in pair(function.code, function.relocations):
        if rel.addend is not None:
            raise ValueError("expected REL, got RELA")
        word, = U32.unpack_from(function.code, rel.offset)
        target = resolve(rel, rel.delta, unit, symbols)
        if rel.type == R_MIPS_26:
            pc = address + rel.offset + WORD
            if target % WORD or target >> 28 != pc >> 28:
                raise ValueError("unaligned or out-of-range R_MIPS_26")
        yield rel, word, target & WORD_MASK


def patch(code, rel, target):
    word, = U32.unpack_from(code, rel.offset)
    if rel.type == R_MIPS_26:
        word = (word & ~JUMP_MASK) | ((target >> 2) & JUMP_MASK)
    elif rel.type == R_MIPS_32:
        word = target & WORD_MASK
    elif rel.type == R_MIPS_HI16:
        # The consumer sign-extends the low half.
        word = (word & ~HALF_MASK) | (((target + SIGN) >> 16) & HALF_MASK)
    elif rel.type == R_MIPS_LO16:
        word = (word & ~HALF_MASK) | (target & HALF_MASK)
    else:
        raise ValueError(f"unsupported relocation type {rel.type}")
    U32.pack_into(code, rel.offset, word)


def relocate(function, address, unit, symbols):
    code = bytearray(function.code)
    for rel, _, target in resolved_targets(function, address, unit, symbols):
        patch(code, rel, target)
    return bytes(code)


def masked(code, relocations):
    result = bytearray(code)
    for rel in relocations:
        patch(result, rel, 0)
    return bytes(result)


def pad(code, size, address=0):
    gap = size - len(code)
    if (not code or len(code) % WORD or size % WORD or gap < 0 or gap >= ALIGNMENT
            or (gap and (address + size) % ALIGNMENT)):
        raise ValueError(f"compiled size {len(code)}, config size {size}: invalid alignment padding")
    return code + bytes(gap)


def placed(unit, name, symbols, records):
    entry = definition(name, symbols)
    record = records.get(entry.address)
    if not record or entry.size != record.size:
        raise ValueError(f"address or size differs from manifest at {entry.address:#x}")
    code = relocate(unit.functions[name], entry.address, unit, symbols)
    return record, pad(code, entry.size, entry.address)


def placed_data(unit, key, symbols, records):
    address = unit.segments[key].address
    record = records.get(address)
    if not record or record.size != unit.segments[key].end - address:
        raise ValueError(f"{key} at {address:#x} differs from data manifest")
    code = relocate(unit.data[key], address, unit, symbols)
    gap = record.size - len(code)
    end = address + record.size
    if gap < 0 or gap >= min(DATA_ALIGNMENT, end & -end):
        raise ValueError(f"compiled size {len(code)}, record size {record.size}: invalid alignment padding")
    return record, code + bytes(gap)


def difference(record, code, disc):
    if disc is None:
        if hashlib.sha256(code).hexdigest() != record.sha256:
            return "SHA-256 differs from manifest"
    else:
        start = record.address - disc.address
        original = disc.data[start:start + record.size]
        offsets = [i for i in range(0, len(code), WORD) if code[i:i+WORD] != original[i:i+WORD]]
        if offsets:
            return f"first differing word at +{offsets[0]:#x} bytes, {len(offsets)} words differ"
    return None
