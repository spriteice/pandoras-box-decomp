"""Read the file tree of an ISO9660 disc image (a PS2 DVD or CD).

Only what the decomp's tools need: walk the directory tree from the primary
volume descriptor and read a file's bytes. Multi-extent files (records with
the multi-extent flag, used for files of 4 GiB and more) are joined.
"""
import struct

SECTOR = 2048
PVD_SECTOR = 16
ROOT_RECORD = 156
FLAG_DIRECTORY = 0x02
FLAG_MULTI_EXTENT = 0x80
CHUNK = 1 << 20


class IsoError(Exception):
    pass


def _records(f, lba, size):
    f.seek(lba * SECTOR)
    data = f.read(size)
    pos = 0
    while pos < len(data):
        rec_len = data[pos]
        if rec_len == 0:
            # Records never span sectors; the rest of this sector is empty.
            pos = (pos // SECTOR + 1) * SECTOR
            continue
        ext_lba, = struct.unpack_from("<I", data, pos + 2)
        ext_size, = struct.unpack_from("<I", data, pos + 10)
        flags = data[pos + 25]
        name_len = data[pos + 32]
        name = data[pos + 33:pos + 33 + name_len]
        pos += rec_len
        if name in (b"\x00", b"\x01"):
            continue
        yield name.decode("ascii", "replace").split(";")[0], ext_lba, ext_size, flags


def _walk(f, lba, size, prefix):
    pending = []
    for name, ext_lba, ext_size, flags in _records(f, lba, size):
        path = prefix + name
        if flags & FLAG_DIRECTORY:
            yield from _walk(f, ext_lba, ext_size, path + "/")
            continue
        pending.append((ext_lba, ext_size))
        if flags & FLAG_MULTI_EXTENT:
            continue
        yield path, pending
        pending = []
    if pending:
        raise IsoError(f"multi-extent file under {prefix or '/'} has no final extent")


def list_files(f):
    """Return [(path, [(lba, size), ...])] for every file, in directory order."""
    f.seek(PVD_SECTOR * SECTOR)
    pvd = f.read(SECTOR)
    if pvd[1:6] != b"CD001":
        raise IsoError("not an ISO9660 image")
    root_lba, = struct.unpack_from("<I", pvd, ROOT_RECORD + 2)
    root_size, = struct.unpack_from("<I", pvd, ROOT_RECORD + 10)
    return list(_walk(f, root_lba, root_size, ""))


def file_size(extents):
    return sum(size for _, size in extents)


def read_chunks(f, extents):
    """Yield the file's bytes in chunks of at most CHUNK."""
    for lba, size in extents:
        f.seek(lba * SECTOR)
        left = size
        while left:
            chunk = f.read(min(left, CHUNK))
            if not chunk:
                raise IsoError("unexpected end of image")
            yield chunk
            left -= len(chunk)


def read_file(f, extents):
    return b"".join(read_chunks(f, extents))
