# Compiler survey

**Game code (`0x100000` to about `0x268000`) was built with SN Systems ee-gcc
2.95.3 build 136, `-Os -G0 -fno-exceptions`.** The library region is not
surveyed yet.

## Evidence

`tools/compiler_id/run.py` compiles every case in `tools/compiler_id/cases/`
with every installed compiler and flag set and counts the instructions that
line up with the original. Each case is one function whose first line names
its address and size. SN builds are assembled with their own assembler, and
fields covered by relocations are masked.

| Test function | Exercises | 2.95.3-136 `-Os` | Best other build |
|---|---|---|---|
| `wadContext::FindData` | loop, recursion, 6 saved registers | exact (65) | 49 |
| `stdDynaStringDB::GetDynaStringNode` | stack temporary, calls | exact (25) | 21 |
| `sys::Boot2` | call sequence | exact (28) | exact (2.9) |
| `vid::Flip` | wrapper | exact (7) | exact (2.9, 2.96) |
| `func_00172870` | int/float conversion | exact (17) | exact (2.95 builds) |
| `func_0017C418` | float stores | exact (9) | exact (all) |
| `func_0018E460` | float constants | exact (13) | exact (all) |
| `func_0021FCE8` | float compare and branch | exact (13) | exact (2.9, 2.95) |
| `func_00183150` | 59-case jump table | exact (15) | exact (2.9, 2.95) |
| `func_001D8730` | biased jump table | exact (21) | exact (2.9, 2.95) |
| `func_0016D148` | jump table, EE 3-operand `mult` | 17 of 22 | 17 |
| `ringBuffer::GetBytes` | buffer copy | 39 of 52 | 30 |

- **GCC 2.x for the EE.** `.rodata` holds 5,845 vtable entries in the GCC 2.x
  `{s16 delta, s16 index, void *pfn}` layout, which GCC 3.x (Itanium ABI) does
  not emit. ELF flags `0x20924001` and 8-byte function alignment fit ee-gcc.
- **SN 2.95, at `-Os`.** Float and switch code comes out the same from every
  SN 2.95 build (2.95.2-273a, 2.95.2-274, 2.95.3-107, 2.95.3-114 and
  2.95.3-136), so those cases confirm SN ee-gcc 2.95 at `-Os` but not the build.
- **Build 136 specifically.** It saves callee-saved registers with `sq` and
  lays out the frame the way the game does (`$ra` saved with `sd` at the
  bottom of the frame, `$s` registers with `sq` above it, `$s0` highest).
  3,672 of the game's 4,052 functions that save `$ra` share that layout. This
  is what separates 136 on `FindData` and `GetDynaStringNode`.
- **`-Os`, not `-O2`.** At `-O2` the loop in `FindData` is strength-reduced
  into a walking pointer; the game keeps the indexed form.
- **`-fno-exceptions`.** The game's `.data` holds exactly one unwind frame;
  every C++ file built with exceptions would add one.
- **`-G0`.** The code makes no `$gp`-relative accesses.
- **Not Metrowerks.** The five Metrowerks 3.0 builds that run without a
  license reach at most 51 of 177 instructions on the first five cases.
- **The library region differs.** From about `0x26BCF0`, where 989snd and
  libkernel start, most functions use another frame layout: the Sony
  libraries were built with another compiler.

## Open: branch-target alignment

The original pads 3,669 branch targets in the game code to 8 bytes with a
`nop`: 91% of the loop heads that would otherwise be misaligned, and about 24%
of other targets.

- No ee-gcc build here does it at `-Os` or `-O2`, and neither SN assembler
  (`as.exe` 2.9-ee-991111b, `Ps2EeAs` 1.9.25) adds it.
- It is not a per-file flag: 1,210 functions have both padded and unpadded
  labels.
- 1,708 of 5,764 game functions (30%) contain such a label and cannot match
  until this is solved. `func_0016D148` misses only on it.

Options: find the later SN tool that did it, or add a step between compiler
and assembler that inserts `.align 3` before the labels the original padded,
listed per function in `config/`. The second is a toolchain exception and
needs the person's approval.

## Source shapes found so far

- Six chained float stores keep `0.0` in `$f0`; separate assignments become
  integer `sw $0`.
- A hash call must be its own statement before the lookup.
- In a pointer test, the null case must come first.
- `ringBuffer::GetBytes` differs in instruction order at the start, most
  likely from the source.

## Running the survey

From the repository root, on at most four processors:

```bat
wsl -d gow-decomp -- env GOW_CPUS=0-3 sh tools/limit.sh python3 tools/compiler_id/run.py
wsl -d gow-decomp -- env GOW_CPUS=0-3 sh tools/limit.sh python3 tools/compiler_id/run.py --only "ee-gcc2.95.3-136" --flags=-Os
wsl -d gow-decomp -- sh tools/limit.sh python3 tools/compiler_id/run.py --diff ee-gcc2.95.3-136 sys_Boot2 --flags=-Os
```

The Metrowerks builds take about 5 seconds per compile under Wine; a full
survey of them takes hours.
