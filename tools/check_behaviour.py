#!/usr/bin/env python3
"""Run near misses beside their originals in the EE interpreter."""
import argparse
from pathlib import Path
import sys
from time import perf_counter

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import behaviour as b
import behaviour_rtl
import check_matches as cm
import elf32
import hash_functions as hf
import matches
import r5900
import setup_toolchain
import unit_layout
import unit_pieces as pieces

BUILD = ROOT / "build/behaviour"
SHF_WRITE, SHF_EXECINSTR = 1, 4
REGINFO_SIZE = 24
FIXTURE_STRIDE = 1 << 16


def memory(elf, cfg):
    info = elf.section(".reginfo").data
    if len(info) != REGINFO_SIZE:
        raise ValueError("invalid .reginfo")
    gp = int.from_bytes(info[-4:], "little")
    readonly, writable = [], []
    for section in elf.sections:
        if not section.flags & elf32.SHF_ALLOC:
            continue
        if (section.flags & SHF_EXECINSTR
                and cfg.return_address in range(section.address, section.address + section.size)):
            raise ValueError("return address in executable section")
        layers = writable if section.flags & SHF_WRITE else readonly
        layers.append((section.address, section.data))
    return b.Snapshot(gp, tuple(readonly), tuple(writable))


def rodata(unit):
    return tuple(range(s.address, s.end) for s in unit.segments.values() if s.section == ".rodata")


class Storage:
    """Place unrecorded near-miss constants outside the program and input ranges."""
    def __init__(self, elf, cfg):
        self.rodata = elf.section(".rodata")
        self.reserved = [cfg.heap, *cfg.io, cfg.vu0_memory, range(cfg.stack, cfg.stack + matches.DATA_ALIGNMENT),
                         range(cfg.return_address, cfg.return_address + hf.WORD)]
        self.reserved.extend(range(s.address, s.address+s.size) for s in elf.sections if s.size)
        self.cursor = max(s.address+s.size for s in elf.sections if s.size and s.flags & elf32.SHF_ALLOC)

    def __call__(self, item):
        if item.section != ".rodata":
            raise ValueError(f"{item.name}: unknown address for writable {item.section} item")
        value = pieces.string_bytes(item)
        if value:
            # SN emits .align 3 for string literals, even in sections with
            # 16-byte-aligned jump tables.
            align = pieces.alignment(item.offset, matches.ALIGNMENT)
            data = self.rodata.data
            pos = data.find(value)
            found = []
            while pos != -1:
                addr = self.rodata.address + pos
                if addr % align == 0:
                    found.append(addr)
                pos = data.find(value, pos + 1)
            if len(found) == 1:
                return found[0]
        size = len(item.part.code)
        for span in sorted(self.reserved, key=lambda s: s.start):
            self.cursor += -self.cursor % matches.DATA_ALIGNMENT
            if self.cursor < span.stop and self.cursor + size > span.start:
                self.cursor = span.stop
        addr = self.cursor + (-self.cursor % matches.DATA_ALIGNMENT)
        self.cursor = addr + size
        if self.cursor > matches.WORD_MASK + 1:
            raise ValueError(f"{item.name}: no scratch space")
        return addr


def placed(unit, name, symbols):
    start = matches.definition(name, symbols).address
    code = matches.relocate(unit.functions[name], start, unit, symbols)
    overlays = []
    for key, section in unit.data.items():
        if unit.segments[key].section != ".rodata":
            continue
        address = unit.segments[key].address
        overlays.append((address, matches.relocate(section, address, unit, symbols)))
    return b.Image(start, code, tuple(overlays), rodata(unit))


def real_cases(compiler, cfg, args):
    elf, _ = hf.original_elf()
    snapshot = memory(elf, cfg)
    text = elf.section(".text")
    symbols = hf.definitions()
    records = hf.load_manifest()
    layout, _ = hf.load_layout(records, elf)
    sources = list(cm.sources())
    if not sources:
        raise ValueError("no sources under src/")
    for source in sources:
        normal, has_near = compiler.compile(source, "check")
        for near in (False, True):
            if near and not has_near:
                continue
            if not near and not (args.all or args.function in normal.functions):
                continue
            unit, dump = compiler.dump(source, near)
            names = cm.added_functions(normal, unit) if near else unit.functions
            unit_name = source.relative_to("src").with_suffix("").as_posix()
            spec = layout.units.get(unit_name, {})
            # The dump also holds the functions that the plan drops.
            try:
                conventions = behaviour_rtl.read(dump, unit.functions)
            except ValueError as error:
                raise ValueError(f"{source}: {error}") from error
            if near and isinstance(spec, unit_layout.Cut):
                base = pieces.bind(normal, unit_name, spec, symbols)
                unit = pieces.Plan(unit, spec, symbols).near(base, Storage(elf, cfg))
            else:
                unit = pieces.bind(unit, unit_name, spec, symbols)
            for name in names:
                if args.function and name != args.function:
                    continue
                candidate = placed(unit, name, symbols)
                record = records[candidate.start]
                offset = candidate.start - text.address
                code = text.data[offset:offset + record.size]
                original = b.Image(candidate.start, code, rodata=rodata(unit))
                yield name, original, candidate, conventions[name], snapshot, "same"


def fixture(source, compiler, cfg):
    expected = source.read_text(encoding="utf-8").partition("\n")[0]
    if not expected.startswith("// "):
        raise ValueError(f"{source}: missing verdict")
    expected = expected[3:]
    original, _ = compiler.dump(source, False)
    candidate, dump = compiler.dump(source, True)
    if len(original.functions) != 1 or original.functions.keys() != candidate.functions.keys():
        raise ValueError(f"{source}: expected one function with the same name")
    name, = original.functions
    # Reserve separate slots just above the generated heap, including a
    # shared address per undefined symbol (even when call order differs).
    external = set()
    start = cfg.heap.stop
    for unit in (original, candidate):
        sections = {}
        for i, key in enumerate(unit_layout.DATA, 1):
            if key in unit.data:
                address = start + i * FIXTURE_STRIDE
                sections[key] = unit_layout.Segment(0, address, address + len(unit.data[key].code),
                                                    key, source.stem)
        unit.bind(source.stem, sections)
        for part in (*unit.functions.values(), *unit.data.values()):
            if len(part.code) > FIXTURE_STRIDE:
                raise ValueError(f"{source}: fixture too large")
            external.update(r.name for r in part.relocations if r.section is None and r.name != name)
    symbols = {name: hf.Definition(start, True, len(original.functions[name].code))}
    for i, symbol in enumerate(sorted(external), len(unit_layout.DATA) + 1):
        symbols[symbol] = hf.Definition(start + i * FIXTURE_STRIDE, False)
    left, right = (placed(unit, name, symbols) for unit in (original, candidate))
    if left.code == right.code:
        raise ValueError(f"{source}: identical placed code")
    interface = behaviour_rtl.read(dump, candidate.functions)[name]
    return source.stem, left, right, interface, b.Snapshot(), expected


def fixtures(compiler, cfg):
    paths = sorted((ROOT / "tests/behaviour").glob("*.cpp"))
    if not paths:
        raise ValueError("no behaviour fixtures")
    for path in paths:
        try:
            yield fixture(path.relative_to(ROOT), compiler, cfg)
        except ValueError as error:
            raise ValueError(f"{path.stem}: {error}") from error


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--fixtures", action="store_true", help="check both builds of each test fixture")
    group.add_argument("--all", action="store_true", help="include matched functions")
    group.add_argument("--function", metavar="NAME", help="check one compiled symbol")
    parser.add_argument("--input", type=int, metavar="N", help="trace one input of --function")
    parser.add_argument("--verbose", action="store_true", help="write details under build/behaviour/")
    args = parser.parse_args(argv)
    if args.input is not None and not args.function:
        parser.error("--input requires --function")
    checked = passed = inputs = steps = 0
    details = []
    problems = []
    try:
        cfg = b.Config.read(setup_toolchain.load(ROOT / "config/behaviour.toml"))
        if args.input is not None and args.input not in range(cfg.maximum):
            raise ValueError("input outside configured budget")
        warnings = setup_toolchain.load(ROOT / "config/compiler_warnings.toml")
        compiler = cm.Compiler(setup_toolchain.load(), cm.Warnings(warnings.get("allow", [])))
        cases = fixtures(compiler, cfg) if args.fixtures else real_cases(compiler, cfg, args)
        BUILD.mkdir(parents=True, exist_ok=True)
        for name, original, candidate, interface, snapshot, expected in cases:
            start = perf_counter()
            checked += 1
            trace = [] if args.input is not None else None
            try:
                verdict = b.check(original, candidate, interface, snapshot, cfg,
                                  b.digest(name), replay=args.input, trace=trace)
            except (ValueError, r5900.Fault) as error:
                problems.append(f"{name}: {error}")
                continue
            if trace is not None:
                (BUILD / "trace.txt").write_text("\n".join([*trace, verdict.summary(), ""]), encoding="utf-8")
            inputs += verdict.inputs
            steps += verdict.steps
            line = f"{name}: {verdict.summary()} | {perf_counter() - start:.4f}s"
            details.append(line)
            if verdict.status == expected:
                passed += 1
            else:
                problems.append(f"{line} (expected {expected})")
        if args.function and not checked:
            problems.append(f"{args.function}: no such compiled function")
        if args.verbose:
            (BUILD / "report.txt").write_text("".join(line + "\n" for line in details), encoding="utf-8")
    except (KeyError, TypeError, OSError, ValueError) as error:
        problems.extend(str(error).splitlines())
    for problem in problems:
        print(problem)
    label = "fixtures" if args.fixtures else "functions" if args.function or args.all else "near misses"
    print(f"{checked} {label} checked, {passed} passed, {inputs} inputs, {steps} instructions, "
          f"{len(problems)} problems")
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
