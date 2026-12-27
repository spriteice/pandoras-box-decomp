"""Read little-endian MIPS ELF32 executables and relocatable objects."""
from dataclasses import dataclass
from struct import Struct

HEADER = Struct("<16sHHIIIIIHHHHHH")
SECTION = Struct("<10I")
SYMBOL = Struct("<IIIBBH")
REL = Struct("<II")
RELA = Struct("<IIi")
EM_MIPS = 8
ET_REL, ET_EXEC = 1, 2
SHT_PROGBITS, SHT_SYMTAB, SHT_STRTAB, SHT_RELA = 1, 2, 3, 4
SHT_NOBITS, SHT_REL = 8, 9
SHF_ALLOC = 2
STT_NOTYPE, STT_OBJECT, STT_FUNC, STT_SECTION = 0, 1, 2, 3
STB_LOCAL, STB_GLOBAL, STB_WEAK = 0, 1, 2
SHN_UNDEF = 0
SHN_ABS, SHN_COMMON = 0xfff1, 0xfff2


@dataclass(frozen=True)
class Section:
    index: int
    name: str
    type: int
    flags: int
    address: int
    offset: int
    size: int
    link: int
    info: int
    entsize: int
    align: int
    data: bytes

    def entries(self, fmt):
        if self.entsize != fmt.size or self.size % fmt.size:
            raise ValueError(f"{self.name}: invalid table or entry size")
        return fmt.iter_unpack(self.data)


@dataclass(frozen=True)
class Symbol:
    name: str
    value: int
    size: int
    type: int
    binding: int
    section: int


@dataclass(frozen=True)
class Relocation:
    section: int
    offset: int
    type: int
    symbol: int
    addend: int | None


def string(table, offset):
    end = table.find(b"\0", offset)
    if end < 0:
        raise ValueError(f"invalid string table offset {offset}")
    return table[offset:end].decode("utf-8")


class Elf:
    def __init__(self, data):
        def read(offset, size):
            if offset + size > len(data):
                raise ValueError(f"truncated ELF at file offset {offset:#x}")
            return data[offset:offset + size]

        (ident, self.type, machine, version, self.entry, _, start, self.flags, hsize,
         _, _, stride, count, names) = HEADER.unpack(read(0, HEADER.size))
        if (ident[:7] != b"\x7fELF\x01\x01\x01" or machine != EM_MIPS or version != 1
                or self.type not in (ET_REL, ET_EXEC) or hsize != HEADER.size):
            raise ValueError("expected little-endian MIPS ELF32 object or executable")
        if stride != SECTION.size or not 0 < names < count:
            raise ValueError("invalid ELF section header table")
        headers = list(SECTION.iter_unpack(read(start, count * stride)))
        if headers[names][1] != SHT_STRTAB:
            raise ValueError("missing section name string table")
        strings = read(*headers[names][4:6])
        self.sections = []
        for index, row in enumerate(headers):
            name, kind, flags, addr, offset, size, link, info, align, entsize = row
            payload = bytes(size) if kind == SHT_NOBITS else read(offset, size)
            self.sections.append(Section(index, string(strings, name), kind, flags,
                                         addr, offset, size, link, info, entsize, align, payload))

        self.symbols = []
        symtab = None
        for table in self.sections:
            if table.type != SHT_SYMTAB:
                continue
            if symtab is not None or table.link >= count or self.sections[table.link].type != SHT_STRTAB:
                raise ValueError("duplicate symbol table or invalid string table link")
            symtab = table.index
            strings = self.sections[table.link].data
            # SN's sh_info undercounts locals. Decode st_info on every row.
            for name, value, size, info, _, section in table.entries(SYMBOL):
                if section >= count and section not in (SHN_ABS, SHN_COMMON):
                    raise ValueError("invalid symbol section index")
                self.symbols.append(Symbol(string(strings, name), value, size,
                                           info & 15, info >> 4, section))

        self.relocations = []
        for table in self.sections:
            if table.type not in (SHT_REL, SHT_RELA):
                continue
            if table.link != symtab or not 0 < table.info < count:
                raise ValueError(f"{table.name}: invalid relocation table link or target")
            fmt = REL if table.type == SHT_REL else RELA
            for offset, info, *extra in table.entries(fmt):
                if info >> 8 >= len(self.symbols):
                    raise ValueError(f"{table.name}: invalid relocation symbol index")
                self.relocations.append(Relocation(table.info, offset, info & 255, info >> 8,
                                                   extra[0] if extra else None))

    def section(self, name):
        matches = [s for s in self.sections if s.name == name]
        if len(matches) != 1:
            raise ValueError(f"expected one {name} section, got {len(matches)}")
        return matches[0]
