#!/usr/bin/env python3
"""Compile each unit and check the placed functions and data against the manifest or disc.

Warnings may have include and function context immediately before them.
Match the file (backslashes changed to slashes) and text after "warning: "
exactly, ignoring only the line and column numbers. Every entry needs a
nonempty why. Duplicate and unused entries fail.
"""
import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import re
import shlex
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import check_sources
import classes
import cxx_scan
import elf32
import hash_functions
import matches
import proc
import progress
import setup_toolchain
import unit_layout
import unit_pieces

BUILD = Path("build/check")
# The lines GCC 2.95 prints before a warning to say where it is.
CONTEXT = re.compile(r"(?:In file included from | +from )(?:[A-Za-z]:)?[^:]+:\d+[:,]|"
                     r"(?:[A-Za-z]:)?[^:]+: (?:In (?:function|method) `.+'|At top level):|"
                     r"(?:[A-Za-z]:)?[^:]+:\d+:   instantiated from (?:here|`.+')")
WARNING = re.compile(r"(.+?):\d+(?::\d+)?: warning: (.+)")


class Warnings:
    def __init__(self, entries):
        self.allowed = set()
        self.used = set()
        for row in entries:
            key = row["file"], row["warning"]
            if key in self.allowed or not all(s.strip() for s in (*key, row["why"])):
                raise ValueError(f"duplicate or incomplete warning entry: {key}")
            self.allowed.add(key)

    def check(self, output):
        problems = []
        context = []
        for line in output.splitlines():
            if CONTEXT.fullmatch(line):
                context.append(line)
                continue
            match = WARNING.fullmatch(line)
            if match:
                key = match[1].replace("\\", "/"), match[2]
                if key in self.allowed:
                    context.clear()
                    self.used.add(key)
                    continue
            problems.extend(f"unexpected compiler output: {s}" for s in [*context, line])
            context.clear()
        return problems + [f"unexpected compiler output: {s}" for s in context]

    def unused(self):
        return [f"{path}: unused warning: {text}" for path, text in sorted(self.allowed - self.used)]


def mentions_nonmatching(depfile):
    # Ask this compiler's preprocessor for the actual include graph, including
    # macro includes and transitive dependencies, during the normal compile.
    deps = depfile.read_text(encoding="utf-8").replace("\\\n", " ")
    _, colon, files = deps.partition(":")
    paths = shlex.split(files)
    if not colon or not paths:
        raise ValueError(f"invalid dependency file {depfile}")
    return any(b"NONMATCHING" in (ROOT / path).read_bytes() for path in paths)


def sources():
    return unit_layout.sources(ROOT)


def added_functions(normal, extra):
    return [name for name in extra.functions if name not in normal.functions]


def near_functions(compiler, source, normal, unit_name, segments, symbols):
    """Bind the NONMATCHING compile and identify only its additions."""
    extra, _ = compiler.compile(source, "near")
    if isinstance(segments, unit_layout.Cut):
        extra = unit_pieces.Plan(extra, segments, symbols).near(normal)
    else:
        extra.bind(unit_name, segments)
    return extra, added_functions(normal, extra)


def game_compiler(output=None):
    config = setup_toolchain.load(ROOT / "config/compiler_warnings.toml")
    return Compiler(setup_toolchain.load(), Warnings(config.get("allow", [])), output=output)


class Compiler:
    def __init__(self, config, warnings, *, output=None):
        self.output = output or BUILD
        if "GOW_COMPILER_DIR" in os.environ:
            config["compiler_dir"] = os.environ["GOW_COMPILER_DIR"]
        problems = setup_toolchain.check_compiler(config)
        if problems:
            raise ValueError("\n".join(problems))
        game = config["game_compiler"]
        driver = Path(config["compiler_dir"]) / game["name"] / game["files"][0]["path"]
        runner = os.environ.get("GOW_WIN32_RUNNER", "wine")
        self.command = [runner, driver.as_posix(), "-c", *shlex.split(game["flags"]),
                        *shlex.split(game.get("keep_labels", "")), "-Iinclude"]
        self.env = dict(os.environ, WINEDEBUG="-all", WINEPREFIX="/opt/wineprefix")
        self.markers = {m["name"] for m in game["text_markers"] if m["why"].strip()}
        if len(self.markers) != len(game["text_markers"]):
            raise ValueError("duplicate compiler marker or missing why")
        self.warnings = warnings

    def _run(self, source, mode, output, extra=(), *, dump=False):
        obj = ROOT / output
        obj.parent.mkdir(parents=True, exist_ok=True)
        obj.unlink(missing_ok=True)
        args = self.command.copy()
        cwd = ROOT
        if dump:
            cwd = obj.parent
            source = ROOT / source
            output = Path(obj.name)
            args[args.index("-Iinclude")] = "-I" + (ROOT / "include").as_posix()
            args.append("-dd")
        if mode == "assembly":
            args[args.index("-c")] = "-S"
        args.extend(extra)
        if mode != "build":
            args.append("-DSKIP_ASM")
        if mode == "near":
            args.append("-DNONMATCHING")
        if mode == "check":
            deps = output.with_suffix(".d")
            (cwd / deps).unlink(missing_ok=True)
            args.append(f"-Wp,-MD,{deps.as_posix()}")
        result = proc.run([*args, "-o", output.as_posix(), source.as_posix()],
                          cwd=cwd, env=self.env, merge=True)
        log = result.stdout
        if dump:
            log = log.replace(ROOT.as_posix() + "/", "")
        problems = self.warnings.check(log)
        if result.returncode:
            problems.append(f"compiler exited {result.returncode}")
        if problems:
            raise ValueError("\n".join(f"{mode}: {p}" for p in problems))
        return obj

    def assembly(self, source, extra=()):
        # Keep the listing beside the generated input in its temporary directory.
        if not (ROOT / source).resolve().is_relative_to(ROOT / BUILD):
            raise ValueError("assembly input must be generated under build/check")
        output = source.with_suffix(".s")
        return self._run(source, "assembly", output, extra).read_text(encoding="utf-8")

    def dump(self, source, near):
        mode = "near" if near else "normal"
        folder = Path("build/behaviour") / source / mode
        dump = ROOT / folder / source.with_suffix(".cc.dbr").name
        dump.unlink(missing_ok=True)
        obj = self._run(source, mode, folder / "unit.o", dump=True)
        unit = matches.Unit(elf32.Elf(obj.read_bytes()), self.markers)
        return unit, dump.read_text(encoding="utf-8")

    def compile(self, source, mode):
        output = self.output / f"{source}.{mode}.o"
        obj = self._run(source, mode, output)
        unit = matches.Unit(elf32.Elf(obj.read_bytes()), self.markers)
        near = mode == "check" and mentions_nonmatching(obj.with_suffix(".d"))
        return unit, near


@dataclass
class Totals:
    units: int = 0
    matched: int = 0
    near: int = 0
    size: int = 0
    total: int = 0
    data: int = 0
    data_total: int = 0

    def report(self, problems, markdown):
        print(f"{self.units} units, {self.matched} functions matched, {self.near} near misses, "
              f"{self.size}/{self.total} .text bytes matched, "
              f"{self.data}/{self.data_total} data bytes matched, {problems} problems")
        if markdown:
            markdown.write_text(
                "| Units | Functions matched | Near misses | Matched / total .text bytes | "
                "Matched / total data bytes | Problems |\n"
                "|---:|---:|---:|---:|---:|---:|\n"
                f"| {self.units} | {self.matched} | {self.near} | {self.size} / {self.total} | "
                f"{self.data} / {self.data_total} | {problems} |\n",
                encoding="utf-8")


class Check:
    def __init__(self, symbols, records, elf=None, *, units=None, data=None):
        self.symbols = symbols
        self.records = records
        self.disc = elf.section(".text") if elf else None
        self.units = units or {}
        self.data = data or {}
        self.elf = elf
        self.owners = {}
        self.assembly_names = None
        # Addresses of the records that matched, and of near misses.
        self.matched = set()
        self.near = set()
        self.matched_data = set()
        self.totals = Totals(total=sum(r.size for r in records.values()))
        self.totals.data_total = sum(r.size for r in self.data.values())
        if self.disc is not None:
            hash_functions.validate(list(records.values()), self.disc.address, self.disc.address + self.disc.size)

    def function(self, source, unit, name, near, build):
        record, code = matches.placed(unit, name, self.symbols, self.records)
        if record.address in self.owners:
            raise ValueError(f"address already claimed by {self.owners[record.address]}")
        self.owners[record.address] = f"{source}: {name}"
        if build is not None:
            if unit.functions[name] != build.functions.get(name):
                raise ValueError("bytes or relocations differ with SKIP_ASM")
            # Section-relative addends can be identical but point at different functions.
            if matches.placed(build, name, self.symbols, self.records)[1] != code:
                raise ValueError("relocation targets differ with SKIP_ASM")
        difference = matches.difference(record, code, self.disc)
        if near:
            unknown = [r for r in unit.functions[name].relocations if r.name in unit.unknown]
            if unknown and self.disc is None:
                print(f"{source}: {name}: unrecorded constant targets, compare with --disc")
            else:
                if unknown:
                    start = record.address - self.disc.address
                    original = self.disc.data[start:start+record.size]
                    difference = matches.masked(code, unknown) != matches.masked(original, unknown)
                if not difference:
                    raise ValueError("matches: remove the NONMATCHING guard")
            self.totals.near += 1
            self.near.add(record.address)
        else:
            if difference:
                raise ValueError(difference)
            self.totals.matched += 1
            self.matched.add(record.address)
            self.totals.size += len(code)

    def section(self, key, normal, build):
        record, code = matches.placed_data(normal, key, self.symbols, self.data)
        if build is not None:
            if normal.data[key] != build.data[key]:
                raise ValueError("bytes or relocations differ with SKIP_ASM")
            if matches.placed_data(build, key, self.symbols, self.data)[1] != code:
                raise ValueError("relocation targets differ with SKIP_ASM")
        disc = self.elf.section(normal.segments[key].section) if self.elf else None
        difference = matches.difference(record, code, disc)
        if difference:
            raise ValueError(difference)
        self.totals.data += len(code)
        self.matched_data.add(record.address)

    def unit(self, source, compiler):
        self.totals.units += 1
        normal, has_near = compiler.compile(source, "check")
        build = compiler.compile(source, "build")[0] if self.disc is not None else None
        problems = []
        unit_name = Path(source).with_suffix("").as_posix().removeprefix("src/")
        segments = self.units.get(unit_name, {})
        raw = normal
        normal = unit_pieces.bind(raw, unit_name, segments, self.symbols, ROOT)
        if build is not None:
            if isinstance(segments, unit_layout.Cut) and (
                    raw.functions != build.functions or raw.data != build.data):
                raise ValueError("bytes or relocations differ with SKIP_ASM")
            build = unit_pieces.bind(build, unit_name, segments, self.symbols, ROOT)
            # INCLUDE_ASM restores original functions omitted by SKIP_ASM.
            # Any other function disappearing from CI's compile is an error.
            omitted = build.functions.keys() - normal.functions.keys()
            if omitted and self.assembly_names is None:
                self.assembly_names = {name for _, name, _ in hash_functions.assembly(ROOT / "asm")
                                       if name}
            for name in sorted(omitted):
                if name not in self.assembly_names:
                    problems.append(f"{source}: {name}: missing with SKIP_ASM and no assembly glabel")

        def check_functions(unit, names, near):
            for name in names:
                try:
                    self.function(source, unit, name, near, None if near else build)
                except ValueError as error:
                    problems.append(f"{source}: {name}: {error}")

        check_functions(normal, normal.functions, False)
        for key in normal.data:
            try:
                self.section(key, normal, build)
            except ValueError as error:
                problems.append(f"{source}: {key}: {error}")
        if has_near:
            try:
                extra, names = near_functions(compiler, source, normal, unit_name, segments,
                                              self.symbols)
            except (OSError, ValueError) as error:
                problems.extend(f"{source}: {line}" for line in str(error).splitlines())
                return problems
            check_functions(extra, names, True)
        if isinstance(segments, unit_layout.Cut):
            # A near miss can be what makes the compiler write the function
            # out, so only the two compiles together show an unused entry.
            used = {*normal.dropped, *(extra.dropped if has_near else ())}
            problems.extend(f"{source}: {name}: unused dropped entry in {unit_layout.UNITS}"
                            for name in sorted(segments.dropped - used))
        return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--disc", action="store_true", help="compare to disc and check the build compile")
    parser.add_argument("--markdown", type=Path, metavar="FILE")
    parser.add_argument("--status", choices=["write", "check"],
                        help=f"write the progress table into {progress.STATUS}, or check it is current")
    args = parser.parse_args(argv)
    problems = []
    totals = Totals()
    try:
        records = hash_functions.load_manifest()
        elf = hash_functions.original_elf()[0] if args.disc else None
        layout, data = hash_functions.load_layout(records, elf, ROOT)
        symbols = hash_functions.definitions()
        problems.extend(classes.check_tables(classes.load_rows(), symbols))
        check = Check(symbols, records, elf, units=layout.units, data=data)
        totals = check.totals
        compiler = game_compiler()
        warnings = compiler.warnings
        for source in sources():
            try:
                problems.extend(check.unit(source, compiler))
            except (OSError, ValueError) as error:
                problems.extend(f"{source}: {line}" for line in str(error).splitlines())
        if not totals.units:
            problems.append("no sources under src/")
        problems.extend(warnings.unused())
        if args.status and not problems:
            regions = progress.load_regions(ROOT / progress.REGIONS)
            counts, rest = progress.tally_functions(records, check.matched, check.near, regions)
            sections = {s.address: s.section for s in layout.data}
            data_counts = progress.tally_data(data, sections, check.matched_data)
            marked = sum(check_sources.markers(file, problems) for file in cxx_scan.scan(ROOT))
            if not problems:
                block = progress.render(regions, counts, rest, data_counts, marked)
                problems.extend(progress.update(ROOT / progress.STATUS, block, args.status == "write"))
        elif args.status:
            problems.append(f"{progress.STATUS.as_posix()}: progress table skipped: "
                            "the match check has problems")
    except (KeyError, TypeError, OSError, ValueError) as error:
        problems.extend(str(error).splitlines())
    for problem in problems:
        print(problem)
    totals.report(len(problems), args.markdown)
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
