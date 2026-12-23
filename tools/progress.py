"""Count matched functions and bytes by region, for the table in docs/status.md.

tools/check_matches.py --status write runs this after a check with no
problems; --status check fails when the table differs from what it would
write. Only counts are written, never names.
"""
from dataclasses import dataclass
from pathlib import Path
import tomllib

STATUS = Path("docs/status.md")
REGIONS = Path("config/regions.toml")
BEGIN = "<!-- progress: written by tools/check_matches.py --status write, never by hand -->"
END = "<!-- progress: end -->"
REST = "Outside the regions"
WRITE = "python3 tools/check_matches.py --status write"


@dataclass(frozen=True)
class Region:
    name: str
    start: int
    end: int


@dataclass
class Count:
    items: int = 0
    matched: int = 0
    near: int = 0
    size: int = 0
    matched_size: int = 0

    def add(self, size, matched, near):
        self.items += 1
        self.size += size
        self.matched += matched
        self.near += near
        self.matched_size += size if matched else 0


def load_regions(path):
    """Return the regions in address order; each needs integer start < end, no overlap."""
    with path.open("rb") as f:
        table = tomllib.load(f)
    regions = []
    for name, entry in table.items():
        if not isinstance(entry, dict):
            raise ValueError(f"{path}: {name}: expected a table")
        start, end = entry.get("start"), entry.get("end")
        if type(start) is not int or type(end) is not int or not 0 <= start < end:
            raise ValueError(f"{path}: {name}: expected integer start below end")
        regions.append(Region(name, start, end))
    regions.sort(key=lambda r: r.start)
    for left, right in zip(regions, regions[1:]):
        if right.start < left.end:
            raise ValueError(f"{path}: {left.name} overlaps {right.name}")
    return regions


def tally_functions(records, matched, near, regions):
    """Count records by the region holding their start; the rest under REST."""
    unknown = (matched | near) - records.keys()
    if unknown or matched & near:
        raise ValueError("matched or near-miss address without a single function record")
    counts = {r.name: Count() for r in regions}
    rest = Count()
    for address, record in records.items():
        region = next((r.name for r in regions if r.start <= address < r.end), None)
        count = counts[region] if region else rest
        count.add(record.size, address in matched, address in near)
    return counts, rest


def tally_data(records, sections, matched):
    """Count data records by ELF section; sections maps each record address to one."""
    if records.keys() != sections.keys() or not matched <= records.keys():
        raise ValueError("data records, sections and matched ranges disagree")
    counts = {}
    for address, record in sorted(records.items()):
        counts.setdefault(sections[address], Count()).add(record.size, address in matched, False)
    return counts


def share(part, whole):
    return f"{100 * part / whole:.2f}%" if whole else "-"


def function_row(name, span, count):
    return (f"| {name} | {span} | {count.matched:,} / {count.items:,} | {count.near:,} | "
            f"{count.matched_size:,} / {count.size:,} | {share(count.matched_size, count.size)} |")


def data_row(name, count):
    return (f"| {name} | {count.matched:,} / {count.items:,} | "
            f"{count.matched_size:,} / {count.size:,} | {share(count.matched_size, count.size)} |")


def render(regions, counts, rest, data, marked=0):
    total = Count()
    for count in (*counts.values(), rest):
        for field in vars(total):
            setattr(total, field, getattr(total, field) + getattr(count, field))
    lines = [BEGIN, "",
             "| `.text` region | Addresses | Functions matched | Near misses | Bytes matched | Share |",
             "|---|---|---:|---:|---:|---:|"]
    lines += [function_row(f"`{r.name}`", f"`{r.start:#010x}`-`{r.end:#010x}`", counts[r.name])
              for r in regions]
    if rest.items:
        lines.append(function_row(REST, "", rest))
    lines += [function_row("All of `.text`", "", total), "",
              f"Functions marked `FAKEMATCH`: {marked}.", "",
              "| Data section | Ranges matched | Bytes matched | Share |",
              "|---|---:|---:|---:|"]
    lines += [data_row(f"`{name}`", count) for name, count in sorted(data.items())]
    lines += ["", END]
    return "\n".join(lines)


def replace(text, block):
    """Put block in place of the one marked range in text."""
    if text.count(BEGIN) != 1 or text.count(END) != 1 or text.index(BEGIN) > text.index(END):
        raise ValueError(f"expected one '{BEGIN}' line before one '{END}' line")
    head, _, tail = text.partition(BEGIN)
    return head + block + tail.partition(END)[2]


def update(path, block, write):
    """Write block into path, or return a problem if path differs from it."""
    old = path.read_text(encoding="utf-8")
    new = replace(old, block)
    if new == old:
        return []
    if write:
        path.write_text(new, encoding="utf-8")
        return []
    return [f"{STATUS.as_posix()}: progress table is out of date: run {WRITE}"]
