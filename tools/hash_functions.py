#!/usr/bin/env python3
"""Write or verify the function and data hashes from the disc and a clean split."""
import argparse
from dataclasses import dataclass
import hashlib
from pathlib import Path
import re
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import elf32
import extract_disc
import unit_layout

CONFIG = ROOT / "config"
MANIFEST = CONFIG / "functions"
DATA = CONFIG / "data"
WORD = 4
# splat's default matchings_path under asm/ (config/SCUS_973.99.yaml sets
# disassemble_all, so the original's code of each decompiled function is
# written there for objdiff).
MATCHINGS = "matchings"
SHARD = 1 << 16
HEADER = "# Written by tools/hash_functions.py from the disc. Never edit by hand.\n"
LABEL = re.compile(r"^\s*glabel\s+([^,\s]+)")
INSTRUCTION = re.compile(r"^\s*/\*\s+[\da-f]+\s+([\da-f]{8})\s+[\da-f]{8}\s*\*/", re.I)


@dataclass(frozen=True)
class Definition:
    address: int
    function: bool
    size: int | None = None


@dataclass(frozen=True)
class Record:
    address: int
    size: int
    sha256: str


def definitions(path=CONFIG / "symbol_addrs.txt"):
    """Read `name = 0x...;` lines with splat's // or ld's /* */ comments."""
    symbols = {}
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"),
                  path.read_text(encoding="utf-8"), flags=re.DOTALL)
    for number, line in enumerate(text.splitlines(), 1):
        code, _, comment = line.partition("//")
        if not code.strip():
            continue
        match = re.fullmatch(r"\s*([^\s=]+)\s*=\s*(0x[\da-fA-F]+)\s*;\s*", code)
        if not match or match[1] in symbols:
            raise ValueError(f"{path}:{number}: invalid or duplicate symbol")
        attrs = dict(re.findall(r"(\w+):([^\s]+)", comment))
        size = int(attrs["size"], 0) if "size" in attrs else None
        symbols[match[1]] = Definition(int(match[2], 16), attrs.get("type") == "func", size)
    return symbols


def original_elf():
    """Return the verified executable and its SHA-1."""
    expected = extract_disc.load_expected()
    name, = expected
    data = (ROOT / "disc" / name).read_bytes()
    error = extract_disc.verify(name, data, expected)
    if error:
        raise ValueError(error)
    return elf32.Elf(data), expected[name]["sha1"]


def original():
    executable, _ = original_elf()
    return executable.section(".text")


def assembly(folder):
    """Yield each instruction's source, optional glabel and VRAM address.

    Skips MATCHINGS: splat's copies of decompiled functions, which the build
    never assembles and which must not stand in for missing assembly."""
    for path in sorted(folder.rglob("*.s")):
        if path.relative_to(folder).parts[0] == MATCHINGS:
            continue
        label = None
        with path.open(encoding="utf-8") as lines:
            for line in lines:
                if match := LABEL.match(line):
                    if label:
                        raise ValueError(f"{path}: glabel missing instruction")
                    label = match[1]
                elif match := INSTRUCTION.match(line):
                    yield path, label, int(match[1], 16)
                    label = None
            if label:
                raise ValueError(f"{path}: glabel missing instruction")


def split_starts(folder, symbols, begin, end):
    """Check actual coverage too. Inferring sizes alone would hide a lost asm file."""
    starts = set()
    covered = bytearray((end - begin) // WORD)

    def cover(address, size, source):
        if address % WORD or size % WORD or size <= 0 or not begin <= address < address + size <= end:
            raise ValueError(f"{source}: invalid .text range at {address:#x}")
        left = (address - begin) // WORD
        right = left + size // WORD
        if any(covered[left:right]):
            raise ValueError(f"{source}: overlapping .text at {address:#x}")
        covered[left:right] = b"\1" * (right - left)

    for path, label, address in assembly(folder):
        if label:
            starts.add(address)
        # splat also emits padding up to the next section.
        if begin <= address < end:
            cover(address, WORD, path)
    for name, entry in symbols.items():
        if entry.function:
            if entry.address not in starts and entry.size is not None:
                cover(entry.address, entry.size, name)
            starts.add(entry.address)
    if 0 in covered:
        raise ValueError(f"gap in split at {begin + WORD * covered.index(0):#x}")
    return sorted(starts)


def validate(records, begin, end):
    cursor = begin
    for r in records:
        if r.address != cursor or r.size <= 0 or r.address % WORD or r.size % WORD:
            raise ValueError(f"gap, overlap or invalid size at {cursor:#x}")
        if not re.fullmatch("[0-9a-f]{64}", r.sha256):
            raise ValueError(f"invalid hash at {cursor:#x}")
        cursor += r.size
    if not records or cursor != end:
        raise ValueError(f"manifest ends at {cursor:#x}, expected {end:#x}")


def generate(text, folder, symbols):
    begin = text.address
    end = begin + text.size
    starts = split_starts(folder, symbols, begin, end)
    records = [Record(a, b - a, hashlib.sha256(text.data[a-begin:b-begin]).hexdigest())
               for a, b in zip(starts, starts[1:] + [end])]
    validate(records, begin, end)
    sizes = {r.address: r.size for r in records}
    for name, entry in symbols.items():
        if entry.function and entry.size is not None and sizes[entry.address] != entry.size:
            raise ValueError(f"{name}: config size does not reach the next start")
    return records


def render(records):
    return render_groups({"function": records})


def render_groups(groups):
    files = {}
    for kind, records in groups.items():
        for r in records:
            name = f"{r.address // SHARD * SHARD:08X}.toml"
            files.setdefault(name, [HEADER]).append(
                f'\n[[{kind}]]\naddress = {r.address:#010x}\nsize = {r.size:#x}\nsha256 = "{r.sha256}"\n')
    return {name: "".join(lines).encode() for name, lines in files.items()}


def read_records(folder, kinds):
    groups = {kind: [] for kind in kinds}
    for path in sorted(folder.glob("*.toml")):
        try:
            with path.open("rb") as f:
                tables = tomllib.load(f)
            if not tables or tables.keys() - groups.keys():
                raise ValueError("unexpected manifest tables")
            for kind, entries in tables.items():
                if not isinstance(entries, list) or not entries:
                    raise ValueError(f"expected {kind} records")
                for entry in entries:
                    record = Record(**entry)
                    if (type(record.address) is not int or type(record.size) is not int
                            or not isinstance(record.sha256, str)):
                        raise ValueError(f"invalid {kind} record")
                    groups[kind].append(record)
        except (ValueError, TypeError) as error:
            raise ValueError(f"{path}: {error}") from error
    for kind, records in groups.items():
        if not records:
            raise ValueError(f"{folder}: empty {kind} manifest")
        try:
            validate(records, records[0].address, records[-1].address + records[-1].size)
        except ValueError as error:
            raise ValueError(f"{folder}: {kind}: {error}") from error
    return groups


def load_manifest(folder=MANIFEST):
    records = read_records(folder, ["function"])["function"]
    return {r.address: r for r in records}


def load_layout(functions, elf=None, root=ROOT):
    groups = read_records(root / "config/data", [key[1:] for key in unit_layout.RECORDED])
    bounds = {".text": range(min(functions), max(a + r.size for a, r in functions.items()))}
    data = {}
    for kind, records in groups.items():
        bounds["." + kind] = range(records[0].address, records[-1].address + records[-1].size)
        data.update((r.address, r) for r in records)
    layout = unit_layout.read(root, elf=elf, bounds=bounds)
    for seg in layout.data:
        if seg.section == ".bss":
            size = seg.end - seg.address
            data[seg.address] = Record(seg.address, size, hashlib.sha256(bytes(size)).hexdigest())
            continue
        r = data.get(seg.address)
        if not r or r.size != seg.end - seg.address:
            raise ValueError(f"{seg.name}: {seg.kind} range {seg.address:#x}..{seg.end:#x} "
                             "differs from data manifest")
    return layout, data


def data_files(elf, layout):
    groups = {}
    for key in unit_layout.RECORDED:
        section = elf.section(key)
        records = []
        for seg in layout.data:
            if seg.section == key:
                start = seg.address - section.address
                size = seg.end - seg.address
                digest = hashlib.sha256(section.data[start:start+size]).hexdigest()
                records.append(Record(seg.address, size, digest))
        validate(records, section.address, section.address + section.size)
        groups[key[1:]] = records
    return render_groups(groups)


def sync(folder, files, write):
    differences = []
    if write:
        folder.mkdir(parents=True, exist_ok=True)
    for name in sorted(files.keys() | {p.name for p in folder.glob("*.toml")}):
        path = folder / name
        if name in files and path.exists() and path.read_bytes() == files[name]:
            continue
        if not write:
            differences.append(f"{path}: differs from the disc and split")
        elif name in files:
            path.write_bytes(files[name])
        else:
            path.unlink()
    return differences


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", action="store_true")
    mode.add_argument("--check", action="store_true")
    args = parser.parse_args(argv)
    try:
        elf, _ = original_elf()
        layout = unit_layout.read(ROOT, elf=elf)
        data = data_files(elf, layout)
        records = generate(elf.section(".text"), ROOT / "asm", definitions())
        files = render(records)
        problems = sync(MANIFEST, files, args.write)
        problems += sync(DATA, data, args.write)
    except (OSError, ValueError) as error:
        print(error)
        return 1
    for problem in problems:
        print(problem)
    hashed = sum(s.section in unit_layout.RECORDED for s in layout.data)
    print(f"{len(records)} functions, {hashed} data ranges, "
          f"{len(files) + len(data)} files, {len(problems)} problems")
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
