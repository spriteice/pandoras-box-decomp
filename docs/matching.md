# Matching

## What counts

- A function is **matched** when the compiled bytes are identical to the
  original's, relocations included, in a build that links the whole
  executable to its SHA-1.
- A **near miss** is behind `#ifdef NONMATCHING`, with a comment directly
  above saying how its code differs. The normal build uses the original
  assembly for it through `INCLUDE_ASM`.
- `FAKEMATCH` marks code that matches but cannot be what the developers wrote,
  with a comment saying why.

## The byte match (on the PC)

The byte match needs the disc, so it runs only on the PC, never in GitHub
Actions, on at most two processors:

```bat
wsl -d gow-decomp -- sh tools/limit.sh make
```

This compares the whole linked executable with the original using `cmp`.

## Match records

`config/functions/*.toml` records each original function's address, size
and SHA-256. The size includes alignment padding up to the next start or
the end of `.text`. The files are grouped by address. A rename leaves
them unchanged.

`config/data/*.toml` records the address, size and SHA-256 of every
`.data` and `.rodata` subsegment, including those still in assembly.
Together they cover both ELF sections exactly. The last range in each
stops at the section end, excluding any gap before the next section.
Never edit either set of records by hand.

On the PC, after a clean split, run these in the distro, one at a time.

```sh
sh tools/limit.sh python3 tools/hash_functions.py --check
sh tools/limit.sh python3 tools/check_matches.py
sh tools/limit.sh python3 tools/check_matches.py --disc
```

- `hash_functions.py --check` verifies the extracted executable and rebuilds
  the records in memory from its `.text`, the split labels and the functions
  in `config/symbol_addrs.txt`. It also hashes the data ranges given by
  `config/SCUS_973.99.yaml`. It checks coverage and every record file.
  When a function or data boundary changes, use `--write` after splitting, review
  the changed ranges and commit the regenerated files.
- `check_matches.py` runs on the PC and in CI. It checks the pinned compiler
  files and compiles every unit with `SKIP_ASM`, which omits assembly includes.
  It places each function at its configured address, applies its relocations
  and adds less than eight bytes of zero padding if needed. A normal function
  must match the recorded size and hash.
- The same check requires each data record to line up with its subsegment.
  It places a unit's `.data` and `.rodata` at their configured starts,
  applies `R_MIPS_32` relocations and checks each padded range against its
  hash. A table word can refer to an offset inside a compiled function.
  [Data padding](units.md#splat-segments) is zero and shorter than 16 bytes.
  The totals include padding. Unknown relocations, missing data entries
  and other nonempty allocated sections fail.
- If a unit or one of its headers mentions `NONMATCHING`, a second compile
  defines it. Functions added by that compile must differ. The check also
  refuses unexpected compiler output and unused warning entries.
- `--disc` compares the placed code and data directly with the original and reports
  the first differing word offset and count. It also compiles each unit
  with assembly enabled and checks the bytes, relocations and resolved
  targets of both code and data against the CI compile.

CI proves agreement with the committed records. Only the PC can verify the
records against the disc, check the effect of `SKIP_ASM` and compare the whole
linked executable. A difference alone says nothing about near-miss behaviour.

## Near-miss behaviour check (planned)

A near miss must do what the original does. The check will run each near miss
beside the original in an R5900 (Emotion Engine) interpreter on the PC, with
the same inputs, and fail on a different result or on code the inputs never
ran.

### The interpreter

`tools/r5900.py` executes EE user code with branch delay slots, 128-bit
registers, both integer pipelines, MMI and COP1. It refuses COP0, COP2
(including VU0 transfers) and reserved encodings. The caller supplies
instruction fetch, data memory and a comparison callback.

The FPU uses integer arithmetic, treats exponent 255 as finite and flushes
exponent zero to signed zero. The model keeps one guard bit when aligning
an addition, truncates toward zero and rounds the product separately in
multiply-adds. It does not model circuit-specific last-bit errors.

After a clean split, compare the decoder with splat and count unsupported
instructions and functions by region.

```sh
sh tools/limit.sh python3 tools/r5900.py --survey
```

Add `--verbose` to write per-function counts to `build/r5900/survey.txt`.

## Diffing

After a [clean split](build.md#extract-and-split), run this from the worktree
root on Windows.

```bat
wsl -d gow-decomp -- sh tools/limit.sh make objdiff
```

Open that folder as a project in [objdiff](toolchain.md#objdiff) on Windows.
Select a unit and then a function. The target on the left is the original
from splat. The base on the right is the compiled object the linker uses.
Both carry the R5900 ELF flag. The project sets `function_reloc_diffs` to
`all` so a different callee shows up even if the instruction words agree.

The build button runs the following command. The generated project supplies
the Linux path to this worktree and objdiff appends the selected base path.
One make invocation updates both sides.

```bat
wsl -d gow-decomp --cd "<worktree in WSL>" -- sh tools/limit.sh make objdiff
```

For a report on every unit, run this in the distro after building.

```sh
sh tools/limit.sh "$GOW_OBJDIFF_CLI" report generate -p . -o build/objdiff/report.json
```

Read `units[].functions[].fuzzy_match_percent` for individual scores.
objdiff compares function symbols, which end before any alignment padding;
the [match checks](#match-records) also cover the padding and verify the
relocated bytes. Use those checks and the byte match to decide whether a
function matches.

Objdiff 3.8.3 takes one base path per unit and has no switch for a
`NONMATCHING` compile. The project shows the normal build, including
`INCLUDE_ASM` where used. Run `check_matches.py` for the near-miss compile.
For a single compiler survey case, use
`tools/compiler_id/run.py --diff <compiler> <case> --flags=-Os`.
