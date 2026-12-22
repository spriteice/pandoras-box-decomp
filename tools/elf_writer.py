"""Tiny in-memory MIPS ELF32 writer for linker inputs and test fixtures."""
from struct import pack

TEXT, DATA, STRINGS, SYMBOLS, RODATA = 1, 2, 3, 4, 7


def object_file(code, symbols=(), rel=(), rela=(), address=0, executable=False,
                data=b"", rodata=b"", data_rel=(), rodata_rel=(), extra=(),
                addresses=None, text_align=4, entry=0, flags=0, data_align=4):
    strings = bytearray(1)

    def intern(name):
        offset = len(strings)
        strings.extend(name.encode() + b"\0")
        return offset

    symtab = bytearray(16)
    for name, value, size, kind, binding, section in symbols:
        symtab.extend(pack("<IIIBBH", intern(name), value, size, binding << 4 | kind, 0, section))

    def rels(entries):
        return b"".join(pack("<II", off, sym << 8 | kind) for off, sym, kind in entries)

    relas = b"".join(pack("<IIi", off, sym << 8 | kind, add) for off, sym, kind, add in rela)
    sections = [
        (intern(".text"), 1, 6, address, code, 0, 0, 0),
        (intern(".data"), 1, 3, 0, data, 0, 0, 0),
        (intern(".strtab"), 3, 0, 0, strings, 0, 0, 0),
        # Only the null symbol is local in a piece. Test inputs with
        # additional locals reproduce SN's sh_info undercount.
        (intern(".symtab"), 2, 0, 0, symtab, STRINGS, 1, 16),
        (intern(".rel.text"), 9, 0, 0, rels(rel), SYMBOLS, TEXT, 8),
        (intern(".rela.text"), 4, 0, 0, relas, SYMBOLS, TEXT, 12),
        (intern(".rodata"), 1, 2, 0, rodata, 0, 0, 0),
        (intern(".rel.rodata"), 9, 0, 0, rels(rodata_rel), SYMBOLS, RODATA, 8),
        (intern(".rel.data"), 9, 0, 0, rels(data_rel), SYMBOLS, DATA, 8),
    ]
    for name, kind, attrs, payload in extra:
        sections.append((intern(name), kind, attrs, 0, payload, 0, 0, 0))
    data = bytearray(52)
    headers = bytearray(40)
    for index, (name, kind, attrs, addr, payload, link, info, stride) in enumerate(sections, 1):
        addr = (addresses or {}).get(index, addr)
        align = text_align if index == TEXT else data_align if index in (DATA, RODATA) else 4
        data.extend(bytes(-len(data) % max(4, align)))
        headers.extend(pack("<10I", name, kind, attrs, addr, len(data), len(payload),
                            link, info, align, stride))
        data.extend(payload)
    data.extend(bytes(-len(data) % 4))
    data[:52] = pack("<16sHHIIIIIHHHHHH", b"\x7fELF\1\1\1", 2 if executable else 1,
                     8, 1, entry, 0, len(data), flags, 52, 0, 0, 40, len(sections) + 1, STRINGS)
    return bytes(data + headers)
