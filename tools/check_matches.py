#!/usr/bin/env python3
"""Compile each unit and check the placed functions against the manifest or disc.

Each compiler output line must be "file:line[:column]: warning: text".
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
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import elf32
import hash_functions
import matches
import setup_toolchain

BUILD = Path("build/check")
SOURCES = {".cpp", ".cc", ".cxx", ".c"}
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
        for line in output.splitlines():
            match = WARNING.fullmatch(line)
            if match:
                key = match[1].replace("\\", "/"), match[2]
                if key in self.allowed:
                    self.used.add(key)
                    continue
            problems.append(f"unexpected compiler output: {line}")
        return problems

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


class Compiler:
    def __init__(self, config, warnings):
        if "GOW_COMPILER_DIR" in os.environ:
            config["compiler_dir"] = os.environ["GOW_COMPILER_DIR"]
        problems = setup_toolchain.check_compiler(config)
        if problems:
            raise ValueError("\n".join(problems))
        game = config["game_compiler"]
        driver = Path(config["compiler_dir"]) / game["name"] / game["files"][0]["path"]
        runner = os.environ.get("GOW_WIN32_RUNNER", "wine")
        self.command = [runner, driver.as_posix(), "-c", *shlex.split(game["flags"]), "-Iinclude"]
        self.env = dict(os.environ, WINEDEBUG="-all", WINEPREFIX="/opt/wineprefix")
        self.markers = {m["name"] for m in game["text_markers"] if m["why"].strip()}
        if len(self.markers) != len(game["text_markers"]):
            raise ValueError("duplicate compiler marker or missing why")
        self.warnings = warnings

    def _run(self, source, mode, output, extra=()):
        obj = ROOT / output
        obj.parent.mkdir(parents=True, exist_ok=True)
        obj.unlink(missing_ok=True)
        args = self.command.copy()
        if mode == "assembly":
            args[args.index("-c")] = "-S"
        args.extend(extra)
        if mode != "build":
            args.append("-DSKIP_ASM")
        if mode == "near":
            args.append("-DNONMATCHING")
        if mode == "check":
            deps = output.with_suffix(".d")
            (ROOT / deps).unlink(missing_ok=True)
            args.append(f"-Wp,-MD,{deps.as_posix()}")
        result = subprocess.run([*args, "-o", output.as_posix(), source.as_posix()],
                                cwd=ROOT, env=self.env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        problems = self.warnings.check(result.stdout)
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

    def compile(self, source, mode):
        output = BUILD / f"{source}.{mode}.o"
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

    def report(self, problems, markdown):
        print(f"{self.units} units, {self.matched} functions matched, {self.near} near misses, "
              f"{self.size}/{self.total} .text bytes matched, {problems} problems")
        if markdown:
            markdown.write_text(
                "| Units | Functions matched | Near misses | Matched / total .text bytes | Problems |\n"
                "|---:|---:|---:|---:|---:|\n"
                f"| {self.units} | {self.matched} | {self.near} | {self.size} / {self.total} | {problems} |\n",
                encoding="utf-8")


class Check:
    def __init__(self, symbols, records, disc=None):
        self.symbols = symbols
        self.records = records
        self.disc = disc
        self.owners = {}
        self.assembly_names = None
        self.totals = Totals(total=sum(r.size for r in records.values()))
        if disc is not None:
            hash_functions.validate(list(records.values()), disc.address, disc.address + disc.size)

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
            if not difference:
                raise ValueError("matches: remove the NONMATCHING guard")
            self.totals.near += 1
        else:
            if difference:
                raise ValueError(difference)
            self.totals.matched += 1
            self.totals.size += len(code)

    def unit(self, source, compiler):
        self.totals.units += 1
        normal, has_near = compiler.compile(source, "check")
        build = compiler.compile(source, "build")[0] if self.disc is not None else None
        problems = []
        if build is not None:
            # INCLUDE_ASM restores original functions omitted by SKIP_ASM.
            # Any other function disappearing from CI's compile is an error.
            omitted = build.functions.keys() - normal.functions.keys()
            if omitted and self.assembly_names is None:
                self.assembly_names = {name for _, name, _ in hash_functions.assembly(ROOT / "asm")
                                       if name}
            for name in sorted(omitted):
                if name not in self.assembly_names:
                    problems.append(f"{source}: {name}: missing with SKIP_ASM and no assembly glabel")

        def check_functions(unit, near):
            for name in unit.functions:
                if near and name in normal.functions:
                    continue
                try:
                    self.function(source, unit, name, near, None if near else build)
                except ValueError as error:
                    problems.append(f"{source}: {name}: {error}")

        check_functions(normal, False)
        if has_near:
            try:
                extra, _ = compiler.compile(source, "near")
            except (OSError, ValueError) as error:
                problems.extend(f"{source}: {line}" for line in str(error).splitlines())
            else:
                check_functions(extra, True)
        return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--disc", action="store_true", help="compare to disc and check the build compile")
    parser.add_argument("--markdown", type=Path, metavar="FILE")
    args = parser.parse_args(argv)
    problems = []
    totals = Totals()
    try:
        check = Check(hash_functions.definitions(), hash_functions.load_manifest(),
                      hash_functions.original() if args.disc else None)
        totals = check.totals
        config = setup_toolchain.load(ROOT / "config/compiler_warnings.toml")
        warnings = Warnings(config.get("allow", []))
        compiler = Compiler(setup_toolchain.load(), warnings)
        for path in sorted((ROOT / "src").rglob("*")):
            if path.suffix.lower() in SOURCES and path.is_file():
                source = path.relative_to(ROOT)
                try:
                    problems.extend(check.unit(source, compiler))
                except (OSError, ValueError) as error:
                    problems.extend(f"{source}: {line}" for line in str(error).splitlines())
        if not totals.units:
            problems.append("no sources under src/")
        problems.extend(warnings.unused())
    except (KeyError, TypeError, OSError, ValueError) as error:
        problems.extend(str(error).splitlines())
    for problem in problems:
        print(problem)
    totals.report(len(problems), args.markdown)
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
