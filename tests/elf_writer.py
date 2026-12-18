"""Tiny in-memory MIPS ELF32 writer for the match tests."""
from struct import pack

TEXT, DATA, STRINGS, SYMBOLS = 1, 2, 3, 4


def words(*values):
    return pack(f"<{len(values)}I", *values)


def object_file(code, symbols=(), rel=(), rela=(), address=0, executable=False):
    strings = bytearray(1)

    def intern(name):
        offset = len(strings)
        strings.extend(name.encode() + b"\0")
        return offset

    symtab = bytearray(16)
    for name, value, size, kind, binding, section in symbols:
        symtab.extend(pack("<IIIBBH", intern(name), value, size, binding << 4 | kind, 0, section))
    rels = b"".join(pack("<II", off, sym << 8 | kind) for off, sym, kind in rel)
    relas = b"".join(pack("<IIi", off, sym << 8 | kind, add) for off, sym, kind, add in rela)
    sections = [
        (intern(".text"), 1, 6, address, code, 0, 0, 0),
        (intern(".data"), 1, 3, 0, bytes(4), 0, 0, 0),
        (intern(".strtab"), 3, 0, 0, strings, 0, 0, 0),
        # Deliberately undercount local symbols as SN does.
        (intern(".symtab"), 2, 0, 0, symtab, STRINGS, 1, 16),
        (intern(".rel.text"), 9, 0, 0, rels, SYMBOLS, TEXT, 8),
        (intern(".rela.text"), 4, 0, 0, relas, SYMBOLS, TEXT, 12),
    ]
    data = bytearray(52)
    headers = bytearray(40)
    for name, kind, flags, addr, payload, link, info, stride in sections:
        data.extend(bytes(-len(data) % 4))
        headers.extend(pack("<10I", name, kind, flags, addr, len(data), len(payload),
                            link, info, 4, stride))
        data.extend(payload)
    data[:52] = pack("<16sHHIIIIIHHHHHH", b"\x7fELF\1\1\1", 2 if executable else 1,
                     8, 1, 0, 0, len(data), 0, 52, 0, 0, 40, len(sections) + 1, STRINGS)
    return bytes(data + headers)
