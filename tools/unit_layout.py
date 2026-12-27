"""Read the single code segment in the project's splat configuration."""
from dataclasses import dataclass
import os
from pathlib import Path
import re
import sys
import tomllib

import cxx_scan
import progress

CONFIG = Path("config/SCUS_973.99.yaml")
UNITS = Path("config/units.toml")
RECORDED = (".data", ".rodata")
DATA = (*RECORDED, ".bss")
SECTIONS = (".text", *DATA)
HEX = r"0x[0-9a-fA-F]+"
NAME = r"\w+(?:/\w+)*"
ENTRY = re.compile(rf"      - \[({HEX}), *(asm|cpp|\.?rodata|\.?data), *({NAME})\]")
BSS = re.compile(rf"      - \{{ type: (\.?bss), vram: ({HEX}), name: ({NAME}) \}}")


@dataclass(frozen=True)
class Segment:
    offset: int
    address: int
    end: int
    kind: str
    name: str

    @property
    def section(self):
        return ".text" if self.kind in ("asm", "cpp") else "." + self.kind.lstrip(".")


def sources(root):
    """Return paths relative to the checkout. Parts must be included directly."""
    files = sorted(p.relative_to(root) for p in (root / "src").rglob("*")
                   if p.suffix.lower() in cxx_scan.SOURCES and p.is_file())
    units = {}
    parts = {}
    for path in sorted(files, key=lambda p: len(p.parts)):
        owner = next((p for p in path.parents if p in units), None)
        if owner:
            parts.setdefault(units[owner], []).append(path)
        elif path.with_suffix("") in units:
            raise ValueError(f"duplicate unit name: {path.with_suffix('')}")
        else:
            units[path.with_suffix("")] = path
    for path, children in parts.items():
        file = cxx_scan.File(path.as_posix(), (root / path).read_text(encoding="utf-8"))
        includes = []
        depth = 0
        for d in file.directives:
            if d.keyword in ("if", "ifdef", "ifndef"):
                depth += 1
            elif d.keyword == "endif":
                depth -= 1
            elif d.keyword == "include" and (match := re.fullmatch(r'"([^"]+)"', d.args)):
                target = Path(os.path.normpath(path.parent / match[1]))
                if depth and target in children:
                    raise ValueError(f"{path}: include {target} unconditionally")
                includes.append(target)
        for child in children:
            if includes.count(child) != 1:
                raise ValueError(f"{path}: include {child} exactly once")
    return sorted(units.values())


@dataclass
class Cut:
    name: str
    region: range
    initialiser: int
    stub: int
    segments: list
    assembly: tuple = ()
    # Names of compiled functions the original's linker removed.
    dropped: frozenset = frozenset()

    def objects(self):
        for seg in self.segments:
            suffix = "cpp" if seg.kind == "cpp" else "c"
            yield f"build/src/{seg.name}.{suffix}.o"


def dropped(rows):
    """Read the unit's functions that the finished game does not hold."""
    names = set()
    if not isinstance(rows, list):
        raise ValueError("expected a list of dropped functions")
    for row in rows:
        if (not isinstance(row, dict) or set(row) != {"function", "why"}
                or not all(isinstance(v, str) and v.strip() for v in row.values())
                or row["function"] in names):
            raise ValueError(f"invalid or duplicate dropped function {row}")
        names.add(row["function"])
    return frozenset(names)


def cuts(root):
    path = root / UNITS
    if not path.exists():
        return {}
    regions = {r.name: range(r.start, r.end) for r in progress.load_regions(root / progress.REGIONS)}
    units = {}
    for name, row in tomllib.loads(path.read_text(encoding="utf-8")).items():
        if (not re.fullmatch(NAME, name) or not isinstance(row, dict)
                or row.keys() - {"dropped"} != {"region", "initialiser", "stub"}
                or not isinstance(row["region"], str) or row["region"] not in regions):
            raise ValueError(f"{path}: invalid cut unit {name}")
        region = regions[row["region"]]
        init, stub = row["initialiser"], row["stub"]
        if (type(init) != int or type(stub) != int or init not in region
                or stub not in region or init >= stub):
            raise ValueError(f"{path}: invalid initialiser or stub for {name}")
        if not (root / f"src/{name}.cpp").is_file():
            raise ValueError(f"{path}: missing src/{name}.cpp")
        try:
            names = dropped(row.get("dropped", []))
        except ValueError as error:
            raise ValueError(f"{path}: {name}: {error}") from error
        units[name] = Cut(name, region, init, stub, [], dropped=names)
    return units


class Layout:
    def __init__(self, segments, cut=None):
        self.segments = segments
        self.data = [s for s in segments if s.section in DATA]
        cut = cut or {}
        self.units = dict(cut)
        for spec in cut.values():
            spec.assembly = tuple(s for s in segments if s.kind == "asm")
        for seg in segments:
            if seg.kind not in ("cpp", *DATA):
                continue
            owner = seg.name.rpartition("/")[0]
            if owner in cut:
                cut[owner].segments.append(seg)
            else:
                sections = self.units.setdefault(seg.name, {})
                if seg.kind in DATA:
                    sections[seg.kind] = seg


def parse(root, path, cut):
    header = {}
    rows = []
    seen = set()
    inside = code = False
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.partition("#")[0].rstrip()
        if not line:
            continue
        where = f"{path}:{number}"
        if line == "    subsegments:":
            if not code or inside or rows or header.keys() != {"start", "vram", "bss_size"}:
                raise ValueError(f"{where}: expected one code segment with start, vram and bss_size")
            delta = header["vram"] - header["start"]
            inside = True
            continue
        if inside and line.startswith("  - "):
            inside = False
        if not inside:
            if line == "    type: code":
                code = True
            elif m := re.fullmatch(rf"    (start|vram|bss_size): ({HEX})", line):
                if m[1] in header:
                    raise ValueError(f"{where}: duplicate {m[1]}")
                header[m[1]] = int(m[2], 16)
            continue
        if m := ENTRY.fullmatch(line):
            offset, kind, name = int(m[1], 16), m[2], m[3]
        elif m := BSS.fullmatch(line):
            offset, kind, name = int(m[2], 16) - delta, m[1], m[3]
        else:
            raise ValueError(f"{where}: unsupported subsegment {line.strip()}")
        if (kind.lstrip("."), name) in seen:
            raise ValueError(f"{where}: duplicate {kind} for {name}")
        seen.add((kind.lstrip("."), name))
        owner = name.rpartition("/")[0]
        if kind in ("cpp", *DATA) and owner in cut:
            expected = f"{owner}/{offset + delta:08X}"
            if kind == "cpp" and offset + delta not in cut[owner].region:
                raise ValueError(f"{where}: {name} outside {owner} region")
            if name != expected:
                raise ValueError(f"{where}: expected {expected}, got {name}")
        elif kind in ("cpp", *DATA) and name in cut:
            raise ValueError(f"{where}: {name} needs an address per piece")
        elif kind == "cpp" and not (root / "src" / f"{name}.cpp").is_file():
            raise ValueError(f"{where}: missing src/{name}.cpp")
        elif kind in DATA and ("cpp", name) not in seen:
            raise ValueError(f"{where}: no cpp unit for {kind} {name}")
        rows.append((where, offset, offset + delta, kind, name))
    if not rows or rows[-1][3].lstrip(".") != "bss":
        raise ValueError(f"{path}: expected subsegments ending in bss")

    for unit in cut:
        if not any(kind == "cpp" and name.rpartition("/")[0] == unit for kind, name in seen):
            raise ValueError(f"{path}: missing cpp pieces for {unit}")
    return rows, header


def read(root, *, elf=None, bounds=None):
    """Take section bounds from the ELF, or from the manifests in CI."""
    path = root / CONFIG
    cut = cuts(root)
    rows, header = parse(root, path, cut)
    delta = header["vram"] - header["start"]
    spans = dict(bounds or {})
    bss = next(addr for _, _, addr, kind, _ in rows if kind.lstrip(".") == "bss")
    spans[".bss"] = range(bss, bss + header["bss_size"])
    if elf is not None:
        for key in SECTIONS:
            section = elf.section(key)
            span = range(section.address, section.address + section.size)
            if section.offset != span.start - delta or spans.get(key, span) != span:
                raise ValueError(f"{path}: {key} range disagrees with ELF")
            spans[key] = span
    segments = []
    if spans[".text"].start != header["vram"]:
        raise ValueError(f"{path}: segment vram disagrees with .text")
    previous_end = header["vram"]
    for key in SECTIONS:
        span = spans[key]
        if span.start < previous_end or not span:
            raise ValueError(f"{path}: overlapping or empty {key}")
        cursor = span.start
        while len(segments) < len(rows):
            i = len(segments)
            where, offset, address, kind, name = rows[i]
            end = min(span.stop, rows[i+1][2]) if i+1 < len(rows) else span.stop
            entry = Segment(offset, address, end, kind, name)
            if entry.section != key:
                break
            if address != cursor or end <= address:
                raise ValueError(f"{where}: invalid {key} range at {address:#x}, expected {cursor:#x}")
            segments.append(entry)
            cursor = end
        if cursor != span.stop:
            raise ValueError(f"{where}: gap or overlap in {key} at {cursor:#x}")
        previous_end = cursor
    if len(segments) != len(rows):
        raise ValueError(f"{rows[len(segments)][0]}: unexpected subsegment")
    return Layout(segments, cut)


def make_units(root):
    """List sources with their linker inputs for Make and objdiff."""
    cut = cuts(root)
    if cut:
        rows, _ = parse(root, root / CONFIG, cut)
        for _, offset, address, kind, name in rows:
            owner = name.rpartition("/")[0]
            if kind in ("cpp", *DATA) and owner in cut:
                cut[owner].segments.append(Segment(offset, address, 0, kind, name))
    for source in sources(root):
        unit = cut.get(source.relative_to("src").with_suffix("").as_posix())
        yield source.as_posix(), list(unit.objects()) if unit else []


if __name__ == "__main__":
    try:
        for source, pieces in make_units(Path(".")):
            print(":".join([source, *pieces]))
    except (ValueError, OSError) as error:
        sys.exit(str(error))
