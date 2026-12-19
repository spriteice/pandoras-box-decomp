#!/usr/bin/env python3
"""Score candidate compilers against functions from SCUS_973.99.

Each file in tools/compiler_id/cases/ holds one C or C++ function and a header line
`// @addr 0x... @size 0x...` naming the function it should reproduce. Every
compiler under /opt/compilers is run over every case at several flag sets,
and the script prints how many instructions line up with the original.

Run inside the gow-decomp WSL distro, from the repository root:

    python3 tools/compiler_id/run.py                     # everything
    python3 tools/compiler_id/run.py --only 'ee-gcc2.95*' --flags '-O2'
    python3 tools/compiler_id/run.py --diff ee-gcc2.95.3-136 sys_Boot2 --flags=-Os

Compared words are normalised so that only compiler output is judged:
fields covered by a relocation are masked, `or rd,rs,$zero` counts as
`daddu rd,rs,$zero`, and `break` codes are ignored.
"""
import argparse
import fnmatch
import os
from pathlib import Path
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ORIG = os.path.join(ROOT, "disc", "SCUS_973.99")
CASES = os.path.join(ROOT, "tools", "compiler_id", "cases")
COMPILERS = "/opt/compilers"
TEXT_FILE_OFFSET = 0x100000 - 0x1000  # .text vram - file offset

sys.path.insert(0, os.path.join(ROOT, "tools"))
import proc  # noqa: E402

GCC_FLAGS = ["-O1", "-O2", "-O3", "-Os", "-O2 -fno-schedule-insns", "-Os -fno-schedule-insns"]
MW_FLAGS = ["-O2", "-O3", "-O4", "-O4,p", "-O4,s"]

BLOCKED = "driver terminated by SIGSYS"
ENV = dict(os.environ, WINEDEBUG="-all", WINEPREFIX="/opt/wineprefix")


def load_cases(names):
    cases = []
    seen = set()
    for path in sorted(Path(CASES).iterdir()):
        if path.suffix not in (".c", ".cpp"):
            continue
        name = path.stem
        if name in seen:
            sys.exit(f"duplicate case name: {name}")
        seen.add(name)
        if names and name not in names:
            continue
        with path.open(encoding="utf-8") as f:
            head = f.readline()
        m = re.search(r"@addr\s+(0x[0-9A-Fa-f]+)\s+@size\s+(0x[0-9A-Fa-f]+)", head)
        if not m:
            sys.exit(f"{path}: first line must be // @addr 0x... @size 0x...")
        cases.append((name, str(path), int(m.group(1), 16), int(m.group(2), 16)))
    return cases


def mw_exe(cdir):
    for name in ("mwccps2.exe", "mwccmips.exe"):
        if os.path.exists(os.path.join(cdir, name)):
            return os.path.join(cdir, name)
    return None


def kind(cdir):
    if mw_exe(cdir):
        return "mw"
    if os.path.exists(os.path.join(cdir, "bin", "ee-gcc.exe")):
        return "sn"
    if os.path.exists(os.path.join(cdir, "bin", "ee-gcc")):
        return "linux"
    return None


def report_frontend(cdir):
    if kind(cdir) == "mw":
        available = True  # Both languages use the same executable.
    else:
        suffix = ".exe" if kind(cdir) == "sn" else ""
        available = any(p.with_name("cc1" + suffix).is_file()
                        for p in Path(cdir).rglob("cc1plus" + suffix))
    print(f"{os.path.basename(cdir)} C front end: {'yes' if available else 'no'}", flush=True)
    return available


def compile_case(cdir, flags, src, work):
    """Return (path to .o, error text)."""
    k = kind(cdir)
    obj = os.path.join(work, "t.o")
    for f in ("t.o", "t.s"):
        if os.path.exists(os.path.join(work, f)):
            os.remove(os.path.join(work, f))
    filename = "t" + Path(src).suffix
    shutil.copy(src, os.path.join(work, filename))
    runner = os.environ.get("GOW_WIN32_RUNNER", "wine")
    fl = flags.split()
    # Pass the same threshold to a separate assembler or the MW equivalent.
    threshold = "0"
    for i, arg in enumerate(fl):
        if arg.startswith("-G"):
            count = 1 if arg != "-G" else 2
            if i + count > len(fl):
                return None, "missing value for -G"
            threshold = arg[2:] or fl[i + 1]
            if k == "mw":
                del fl[i:i + count]
            break
    else:
        if k != "mw":
            fl.append("-G0")
    if k == "sn":
        cmd = [runner, os.path.join(cdir, "bin", "ee-gcc.exe"), "-c", *fl, "-o", "t.o", filename]
    elif k == "mw":
        lang = "c" if filename == "t.c" else "c++"
        cmd = [runner, mw_exe(cdir), "-c", "-lang", lang, *fl,
               "-nostdinc", "-sdatathreshold", threshold, "-o", "t.o", filename]
    else:
        cmd = [os.path.join(cdir, "bin", "ee-gcc"), "-S", *fl, "-o", "t.s", filename]
    try:
        r = proc.run(cmd, cwd=work, env=ENV, timeout=120)
    except subprocess.TimeoutExpired:
        return None, "timed out"
    if r.returncode == -signal.SIGSYS:
        return None, BLOCKED
    if k == "linux" and os.path.exists(os.path.join(work, "t.s")):
        r = subprocess.run(["mips-linux-gnu-as", "-EL", "-march=r5900", "-mabi=eabi", "-G" + threshold,
                            "-o", "t.o", "t.s"], cwd=work, capture_output=True, text=True)
    if not os.path.exists(obj):
        return None, (r.stdout + r.stderr).strip().replace("\n", " ")[:160]
    return obj, ""


def text_and_relocs(obj, work):
    """Bytes of the first function in .text and the offsets of relocated words."""
    out = os.path.join(work, "t.bin")
    subprocess.run(["mips-linux-gnu-objcopy", "-O", "binary", "-j", ".text", obj, out], check=True)
    data = open(out, "rb").read()
    rel = subprocess.run(["mips-linux-gnu-readelf", "-rW", obj], capture_output=True, text=True).stdout
    relocs = {}
    section = None
    for line in rel.splitlines():
        m = re.match(r"Relocation section '([^']+)'", line)
        if m:
            section = m.group(1)
            continue
        if section and section.endswith(".text"):
            parts = line.split()
            if len(parts) >= 3 and re.fullmatch(r"[0-9a-f]+", parts[0]):
                relocs[int(parts[0], 16)] = parts[2]
    return data, relocs


def norm(w, rtype=None):
    op = w >> 26
    if rtype and "26" in rtype or op in (2, 3):
        return w & 0xFC000000
    if rtype and ("HI16" in rtype or "LO16" in rtype or "GPREL" in rtype):
        return w & 0xFFFF0000
    if op == 0 and (w & 0x3F) == 0x0D:  # break: code field differs by assembler
        return 0x0D
    if op == 0 and (w & 0x7FF) == 0x25 and ((w >> 16) & 31) == 0:
        return (w & ~0x7FF) | 0x2D  # or rd,rs,zero -> daddu rd,rs,zero
    return w


def words(data):
    return [struct.unpack_from("<I", data, i)[0] for i in range(0, len(data) - 3, 4)]


def score(orig, built, relocs):
    a = words(orig)
    b = words(built)
    # Trailing zero words are alignment padding or a final delay-slot nop;
    # trim both sides alike so neither counts as a difference.
    while b and b[-1] == 0:
        b.pop()
    while a and a[-1] == 0:
        a.pop()
    na = [norm(w, relocs.get(i * 4)) for i, w in enumerate(a)]
    nb = [norm(w, relocs.get(i * 4)) for i, w in enumerate(b)]
    same = sum(1 for x, y in zip(na, nb) if x == y)
    return same, len(na), len(nb), na == nb, na, nb


def disasm(data):
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        f.write(data)
    out = subprocess.run(["mips-linux-gnu-objdump", "-D", "-b", "binary", "-m", "mips:5900", "-EL",
                          "-M", "no-aliases", "--no-show-raw-insn", f.name],
                         capture_output=True, text=True).stdout
    os.unlink(f.name)
    return [" ".join(l.split("\t")[1:]) for l in out.splitlines() if re.match(r"\s+[0-9a-f]+:\t", l)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="*", help="glob of compiler directory names")
    ap.add_argument("--flags", action="append", help="flag set to try (repeatable)")
    ap.add_argument("--cases", nargs="*", help="case names (default: all)")
    ap.add_argument("--diff", nargs=2, metavar=("COMPILER", "CASE"),
                    help="print one compile side by side with the original "
                         "(flags from the first --flags, default -Os)")
    args = ap.parse_args()

    orig_elf = Path(ORIG).read_bytes()
    work = tempfile.mkdtemp()
    try:
        if args.diff:
            cname, case = args.diff
            flags = args.flags[0] if args.flags else "-Os"
            (name, src, addr, size), = load_cases([case])
            orig = orig_elf[addr - TEXT_FILE_OFFSET:addr - TEXT_FILE_OFFSET + size]
            cdir = os.path.join(COMPILERS, cname)
            if not report_frontend(cdir) and src.endswith(".c"):
                sys.exit("missing C front end")
            obj, err = compile_case(cdir, flags, src, work)
            if not obj:
                sys.exit(err)
            built, relocs = text_and_relocs(obj, work)
            same, n, nb, ok, na, nbw = score(orig, built, relocs)
            print(f"{cname} {flags} {case}: {same}/{n} instructions, built {nb}{'  MATCH' if ok else ''}")
            da, db = disasm(orig), disasm(built)
            for i in range(max(len(na), len(nbw))):
                x = da[i] if i < len(na) else ""
                y = db[i] if i < len(nbw) else ""
                mark = " " if i < len(na) and i < len(nbw) and na[i] == nbw[i] else "X"
                print(f"  {mark} {x:34} {y}")
            return

        cases = load_cases(args.cases)
        compilers = sorted(d for d in os.listdir(COMPILERS)
                           if not d.startswith("_") and fnmatch.fnmatch(d, args.only)
                           and kind(os.path.join(COMPILERS, d)))
        has_c = {name: report_frontend(os.path.join(COMPILERS, name)) for name in compilers}
        width = max(14, max(len(c[0]) for c in cases))
        print("compiler                 flags                     " +
              "  ".join(f"{c[0]:>{width}}" for c in cases) + "   total")
        for cname in compilers:
            cdir = os.path.join(COMPILERS, cname)
            blocked = False
            flag_sets = args.flags or (MW_FLAGS if kind(cdir) == "mw" else GCC_FLAGS)
            for flags in flag_sets:
                cells, tot_same, tot_n = [], 0, 0
                for name, src, addr, size in cases:
                    orig = orig_elf[addr - TEXT_FILE_OFFSET:addr - TEXT_FILE_OFFSET + size]
                    obj = None
                    if not blocked and (has_c[cname] or not src.endswith(".c")):
                        obj, err = compile_case(cdir, flags, src, work)
                        if err == BLOCKED:
                            print(f"{cname}: {err}, skipping remaining compiles")
                            blocked = True
                    if not obj:
                        cells.append(f"{'error':>{width}}")
                        tot_n += size // 4
                        continue
                    built, relocs = text_and_relocs(obj, work)
                    same, n, nb, ok, _, _ = score(orig, built, relocs)
                    tot_same += same
                    tot_n += n
                    cells.append(f"{('=' if ok else '') + f'{same}/{n}':>{width}}")
                print(f"{cname:24} {flags:25} " + "  ".join(cells) + f"   {tot_same}/{tot_n}")
                sys.stdout.flush()
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
