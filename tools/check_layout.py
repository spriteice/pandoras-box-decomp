#!/usr/bin/env python3
"""Measure field offsets with the pinned game compiler."""
from dataclasses import dataclass
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_decls
import check_matches
import cxx_scan
import setup_toolchain

ACCESS = ["-Dprivate=public", "-Dprotected=public"]
LABEL = "layout_offset_"


@dataclass
class Probe:
    location: str
    expression: str
    expected: dict[str, int]


def probes(files):
    for file in files:
        for typ in file.types:
            if typ.kind not in ("struct", "class"):
                continue
            for field in typ.members:
                expected = {}
                name = check_decls.FIELD.fullmatch(field.name)
                comment = check_decls.OFFSET.match(field.comment)
                if name:
                    expected["name"] = int(name[1], 16)
                if comment:
                    expected["comment"] = int(comment[1], 16)
                if expected:
                    loc = f"{file.path}:{field.line}: {typ.name}::{field.name}"
                    if file.source:
                        raise ValueError(f"{loc}: move the type to a header for layout checks")
                    if field.bits:
                        raise ValueError(f"{loc}: a bit-field has no address; give the offset of its word")
                    yield Probe(loc, f"(int)&(({typ.name} *)0)->{field.name}", expected)


def translation_unit(files, fields):
    headers = [f'#include "{file.path.removeprefix("include/")}"'
               for file in files if not file.source]
    globals_ = [f"int {LABEL}{i} = {probe.expression};" for i, probe in enumerate(fields)]
    return "\n".join(headers + globals_) + "\n"


def offsets(assembly):
    values = {}
    lines = iter(assembly.splitlines())
    for line in lines:
        label = re.fullmatch(rf"{LABEL}(\d+):", line.strip())
        if label:
            value = re.fullmatch(r"\.word\s+(\d+)", next(lines, "").strip())
            index = int(label[1])
            if not value or index in values:
                raise ValueError(f"invalid or duplicate layout value at {line}")
            values[index] = int(value[1])
    return values


def compare(fields, assembly):
    values = offsets(assembly)
    problems = []
    for i, probe in enumerate(fields):
        if i not in values:
            problems.append(f"{probe.location}: missing {LABEL}{i} in compiler output")
            continue
        actual = values[i]
        for source, expected in probe.expected.items():
            if expected != actual:
                problems.append(f"{probe.location} is at 0x{actual:X}, its {source} says 0x{expected:X}")
    return problems


def check(files):
    fields = list(probes(files))
    config = setup_toolchain.load(cxx_scan.ROOT / "config/compiler_warnings.toml")
    # check_matches checks unused warnings across the actual game units.
    warnings = check_matches.Warnings(config.get("allow", []))
    compiler = check_matches.Compiler(setup_toolchain.load(), warnings)
    build = cxx_scan.ROOT / check_matches.BUILD
    build.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=build) as tmp:
        source = Path(tmp) / "layout.cpp"
        source.write_text(translation_unit(files, fields), encoding="utf-8")
        assembly = compiler.assembly(source.relative_to(cxx_scan.ROOT), ACCESS)
    return compare(fields, assembly)


if __name__ == "__main__":
    sys.exit(cxx_scan.report(check))
