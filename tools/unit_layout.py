"""Read the single code segment in the project's splat configuration."""
from dataclasses import dataclass
from pathlib import Path
import re

CONFIG = Path("config/SCUS_973.99.yaml")
DATA = (".data", ".rodata")
SECTIONS = (".text", *DATA, ".bss")
HEX = r"0x[0-9a-fA-F]+"
NAME = r"\w+(?:/\w+)*"
ENTRY = re.compile(rf"      - \[({HEX}), *(asm|cpp|\.?rodata|\.?data), *({NAME})\]")
BSS = re.compile(rf"      - \{{ type: bss, vram: ({HEX}), name: ({NAME}) \}}")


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


class Layout:
    def __init__(self, segments):
        self.segments = segments
        self.data = [s for s in segments if s.section in DATA]
        self.units = {s.name: {} for s in segments if s.kind == "cpp"}
        for s in self.data:
            if s.kind in DATA:
                self.units[s.name][s.kind] = s


def parse(root, path):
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
            offset, kind, name = int(m[1], 16) - delta, "bss", m[2]
        else:
            raise ValueError(f"{where}: unsupported subsegment {line.strip()}")
        if (kind.lstrip("."), name) in seen:
            raise ValueError(f"{where}: duplicate {kind} for {name}")
        seen.add((kind.lstrip("."), name))
        if kind == "cpp" and not (root / "src" / f"{name}.cpp").is_file():
            raise ValueError(f"{where}: missing src/{name}.cpp")
        if kind in DATA and ("cpp", name) not in seen:
            raise ValueError(f"{where}: no cpp unit for {kind} {name}")
        rows.append((where, offset, offset + delta, kind, name))
    if not rows or rows[-1][3] != "bss":
        raise ValueError(f"{path}: expected subsegments ending in bss")

    return rows, header


def read(root, *, elf=None, bounds=None):
    """Take section bounds from the ELF, or from the manifests in CI."""
    path = root / CONFIG
    rows, header = parse(root, path)
    delta = header["vram"] - header["start"]
    spans = dict(bounds or {})
    spans[".bss"] = range(rows[-1][2], rows[-1][2] + header["bss_size"])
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
    return Layout(segments)
