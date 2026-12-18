"""Extract, relocate and compare individual functions from SN objects."""
from dataclasses import dataclass
import hashlib
import re
from struct import Struct

import elf32
from hash_functions import WORD

R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 2, 4, 5, 6
PLACEHOLDER = re.compile(r"(?:func|D|B|jtbl|handler)_([0-9a-fA-F]{8})")
ALIGNMENT = 8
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


@dataclass(frozen=True)
class Function:
    code: bytes
    relocations: tuple[Fixup, ...]


class Unit:
    def __init__(self, obj, markers):
        text = obj.section(".text")
        if obj.type != elf32.ET_REL or text.type != elf32.SHT_PROGBITS:
            raise ValueError("expected relocatable object with .text bytes")
        self.starts = {}
        self.functions = {}
        symbols = []
        for s in obj.symbols:
            if s.section != text.index:
                if s.type == elf32.STT_FUNC and s.section != elf32.SHN_UNDEF:
                    raise ValueError(f"{s.name}: function outside .text")
                continue
            if s.type == elf32.STT_SECTION:
                if s.value or s.size:
                    raise ValueError("invalid .text section symbol")
                continue
            if (s.type == elf32.STT_NOTYPE and s.binding == elf32.STB_LOCAL
                    and not s.value and not s.size and s.name in markers):
                continue
            if s.type != elf32.STT_FUNC or not s.size or not s.name:
                raise ValueError(f"{s.name}: expected named FUNC with nonzero size in .text")
            symbols.append(s)

        relocations = {}
        for index, r in enumerate(obj.relocations):
            if r.section == text.index:
                if r.offset % WORD or r.offset >= text.size or r.offset in relocations:
                    raise ValueError(f"invalid or duplicate relocation at .text+{r.offset:#x}")
                relocations[r.offset] = index, r

        cursor = 0
        for s in sorted(symbols, key=lambda s: s.value):
            end = s.value + s.size
            if (s.name in self.functions or s.value < cursor or end > text.size
                    or s.value % WORD or s.size % WORD):
                raise ValueError(f"{s.name}: invalid, duplicate or overlapping function")
            if any(text.data[cursor:s.value]):
                raise ValueError(f"{s.name}: unclaimed code before function")
            fixups = []
            # Pair in relocation table order, which can differ from instruction order.
            owned = [relocations.pop(offset) for offset in range(s.value, end, WORD)
                     if offset in relocations]
            for _, r in sorted(owned):
                target = obj.symbols[r.symbol]
                section = None
                if target.type == elf32.STT_SECTION or target.section not in (elf32.SHN_UNDEF, text.index):
                    if not 0 < target.section < len(obj.sections):
                        raise ValueError(f"{s.name}: invalid section relocation")
                    section = obj.sections[target.section].name
                fixups.append(Fixup(r.offset - s.value, r.type, target.name, section, r.addend))
            self.starts[s.value] = s.name
            self.functions[s.name] = Function(text.data[s.value:end], tuple(fixups))
            cursor = end
        if relocations or any(text.data[cursor:]):
            raise ValueError("unclaimed code or relocation in .text")


def definition(name, symbols):
    entry = symbols.get(name)
    if not entry or not entry.function or not entry.size:
        raise ValueError(f"add {name} with address, type:func and size:0x... to config/symbol_addrs.txt")
    return entry


def resolve(rel, addend, starts, symbols):
    if rel.section is not None:
        if rel.section != ".text":
            raise ValueError(f"unsupported relocation against {rel.section}")
        if addend not in starts:
            raise ValueError(f".text+{addend:#x} is not a function start")
        return definition(starts[addend], symbols).address
    if rel.name in symbols:
        return symbols[rel.name].address + addend
    match = PLACEHOLDER.fullmatch(rel.name)
    if match:
        return int(match[1], 16) + addend
    raise ValueError(f"unknown relocation symbol {rel.name}")


def resolved_targets(function, address, starts, symbols):
    """Yield (fixup, original word, target) in pairing order."""
    pending = {}
    high_parts = {}
    for rel in function.relocations:
        if rel.addend is not None:
            raise ValueError("expected REL, got RELA")
        word, = U32.unpack_from(function.code, rel.offset)
        key = (rel.name, rel.section)
        if rel.type == R_MIPS_26:
            # A named external has a signed word addend. A section symbol
            # instead gives an offset from the start of the input section.
            field = word & JUMP_MASK
            if rel.section is None and field & JUMP_SIGN:
                field -= JUMP_MASK + 1
            target = resolve(rel, field << 2, starts, symbols)
            pc = address + rel.offset + WORD
            if target % WORD or target >> 28 != pc >> 28:
                raise ValueError("unaligned or out-of-range R_MIPS_26")
        elif rel.type == R_MIPS_32:
            target = resolve(rel, word, starts, symbols) & WORD_MASK
        elif rel.type == R_MIPS_HI16:
            pending.setdefault(key, []).append((rel, word))
            continue
        elif rel.type == R_MIPS_LO16:
            low = (word & HALF_MASK) - ((word & SIGN) << 1)
            for fixup, high in pending.pop(key, []):
                high_parts[key] = (high & HALF_MASK) << 16
                target = resolve(rel, high_parts[key] + low, starts, symbols)
                yield fixup, high, target
            # Several LO16s can use a single HI16. For a section symbol we
            # need the full object offset to find the referenced function.
            target = resolve(rel, high_parts.get(key, 0) + low, starts, symbols)
        else:
            raise ValueError(f"unsupported relocation type {rel.type}")
        yield rel, word, target
    if pending:
        raise ValueError("R_MIPS_HI16 without following R_MIPS_LO16 for the same symbol")


def relocate(function, address, starts, symbols):
    code = bytearray(function.code)
    for rel, word, target in resolved_targets(function, address, starts, symbols):
        if rel.type == R_MIPS_26:
            word = (word & ~JUMP_MASK) | ((target >> 2) & JUMP_MASK)
        elif rel.type == R_MIPS_32:
            word = target
        elif rel.type == R_MIPS_HI16:
            # The consumer sign-extends the low half, so round the high half up.
            upper = ((target + SIGN) >> 16) & HALF_MASK
            word = (word & ~HALF_MASK) | upper
        elif rel.type == R_MIPS_LO16:
            word = (word & ~HALF_MASK) | (target & HALF_MASK)
        U32.pack_into(code, rel.offset, word)
    return bytes(code)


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
    code = relocate(unit.functions[name], entry.address, unit.starts, symbols)
    return record, pad(code, entry.size, entry.address)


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
