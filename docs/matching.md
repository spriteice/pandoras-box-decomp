# Matching

## What counts

- A function is **matched** when the compiled bytes are identical to the
  original's, relocations included, in a build that links the whole
  executable to its SHA-1.
- A **near miss** is behind `#ifdef NONMATCHING`, with a comment directly
  above saying how its code differs. The normal build uses the original
  assembly from its `asm` range in the split.
- Put `// FAKEMATCH: <reason>` directly above a matching definition that
  cannot be what the developers wrote. Never mark a near miss. The progress
  table counts each marked function once.

## Before a merge

Run all checks on the PC from a clean checkout in the distro.

```sh
sh tools/limit.sh python3 tools/check_all.py
```

This deletes `asm/`, splits again and runs the byte match and the other
checks under one lock. Put `build/check_all/summary.md` in the PR. It gives
the commit, UTC times and results. Each command has a log beside it. A
change in HEAD or git status during the run fails the check. Add `--draft`
to check uncommitted work. A draft proves nothing about a commit.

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

`.bss` has no bytes on disc. The checks make a record of zeros in memory
for each range in the split. These records count towards progress and stay
out of `config/data/` and the hash tool's range count. For a cut unit,
a match shows that the pieces cover the range and the code refers to the
recorded addresses. There are no initial values to compare.

`config/constants.toml` lists each cut unit's unnamed constants and local
objects in input order. Each row gives the address and first compiled
function that refers to it, or an empty string. Named global objects use
`config/symbol_addrs.txt`. Run `tools/unit_pieces.py --write` through
`tools/limit.sh` to regenerate the rows from the disc.

On the PC, after a clean split, run these in the distro, one at a time.

```sh
sh tools/limit.sh python3 tools/hash_functions.py --check
sh tools/limit.sh python3 tools/unit_pieces.py --check
sh tools/limit.sh python3 tools/check_matches.py
sh tools/limit.sh python3 tools/check_matches.py --disc
```

- `hash_functions.py --check` verifies the extracted executable and rebuilds
  the records in memory from its `.text`, the split labels and the functions
  in `config/symbol_addrs.txt`. It also hashes the data ranges given by
  `config/SCUS_973.99.yaml`. It checks coverage and every record file.
  When a function or data boundary changes, use `--write` after splitting, review
  the changed ranges and commit the regenerated files.
- `unit_pieces.py --check` pairs HI16 and LO16 relocations across the
  entire input section. It checks instructions outside relocated fields,
  reads the original targets from the disc and requires all users to agree.
  An unused constant must follow its predecessor at the input alignment
  and match the bytes there. An unused `.bss` item fails. Every function
  and constant needs a range.
  Ordinary functions must appear in address order before the inline block.
  The order within that block is still unknown.
- `check_matches.py` runs on the PC and in CI. It checks the pinned compiler
  files and compiles every unit with `SKIP_ASM`, which omits assembly includes.
  It places each function at its configured address, applies its relocations
  and adds less than eight bytes of zero padding if needed. A normal function
  must match the recorded size and hash.
- The same check requires each data record to line up with its subsegment.
  It checks constant counts and first users, places each data range,
  applies `R_MIPS_32` relocations and checks each padded range against its
  hash. A table word can refer to an offset inside a compiled function.
  [Data padding](units.md#splat-segments) is zero and shorter than 16 bytes.
  The totals include padding. Unknown relocations, missing data entries
  and other nonempty allocated sections fail.
- If a unit or one of its headers mentions `NONMATCHING`, a second compile
  defines it. Functions added by that compile must differ. When a new
  constant's address is unknown, CI reports that the disc is needed.
  `--disc` masks only those relocation fields. Agreement elsewhere means
  the guard should come off. The normal build must then match in full.
  Include and function context must lead to an allowed warning.
  Unexpected compiler output and unused warning entries fail.
- `--status write` rewrites the [progress table](status.md#progress) in
  `docs/status.md` after a check with no problems: matched functions, near
  misses and bytes for each region of `config/regions.toml` and the rest of
  `.text`, and matched ranges and bytes for each data section. Counts only.
  `--status check` fails when the table differs; CI runs it. Both work with
  or without `--disc`.
- `--disc` compares the placed code and data directly with the original and reports
  the first differing word offset and count. It also compiles each unit
  with assembly enabled and checks the bytes, relocations and resolved
  targets of both code and data against the CI compile.

CI proves agreement with the committed records. Only the PC can verify the
records against the disc, check the effect of `SKIP_ASM` and compare the whole
linked executable. A difference alone says nothing about near-miss behaviour.

## Near-miss behaviour check

After `cmp`, `make` runs `tools/check_behaviour.py` on every function added
by the `NONMATCHING` compile. Each must agree with the original on generated
inputs, and those inputs must run every instruction in both versions.
Passing this check leaves the function a near miss. Only the byte match
counts toward progress.

Run these separately through the processor limit on the PC. Use the
compiled symbol name for `NAME`. Input numbers start at zero.

```sh
sh tools/limit.sh python3 tools/check_behaviour.py
sh tools/limit.sh python3 tools/check_behaviour.py --all --verbose
sh tools/limit.sh python3 tools/check_behaviour.py --function NAME
sh tools/limit.sh python3 tools/check_behaviour.py --function NAME --input 17
sh tools/limit.sh python3 tools/check_behaviour.py --fixtures
```

`--all` includes matched functions. It is a test of the checker, not of the
functions: identical bytes behave the same. The [merge checks](#before-a-merge)
leave it out (spriteice's choice on 2026-12-24), because inputs that miss part
of a matched function would fail the run. Use it after changing the checker or
`tools/r5900.py`. `--verbose` writes per-function results
to `build/behaviour/report.txt`. Replay rebuilds the input sequence up to
the requested number and writes both instruction and event traces to
`build/behaviour/trace.txt`. A single replay checks that input alone.
`--fixtures` needs the compiler but no disc. It checks both builds of each
file in `tests/behaviour/` against its first-line verdict, refusing identical
placed code.

### What the caller and callees see

The checker relocates each function and its unit's data, decodes both
versions before execution and compares events in order. A new non-empty
string gets its original address if its bytes including the terminator
occur at just one aligned place in the original `.rodata`. Other unrecorded
read-only constants use scratch space outside program sections and configured
ranges. Writable objects need known addresses in both versions.

- Calls must agree on the target, argument registers and outgoing stack
  bytes after the delay slot. The final `-dd` compiler dump lists those
  arguments and the return modes. It pairs with the candidate's linking
  instructions in code order. The original uses the candidate's conventions
  in execution order. Unknown forms and inconsistent counts fail.
  QI, HI, SI and DI compare the low 64 bits, TI all 128, and SF all 32
  floating-point bits. A jump outside the function ends execution as a tail
  call. Without a linking instruction the checker conservatively compares
  all argument registers, the saved registers and the return address.
- System calls compare `$v1` and `$a0` through `$a3`. Calls and system calls
  use stubs that generate the same results and clobber the same volatile
  registers by event number. They never write memory. Bugs that depend on
  a callee updating an object can escape this check.
- Each hardware access compares direction, address, width and value.
  A hardware read gets a generated value. A break, taken trap or integer
  overflow ends execution and compares the kind and code.
- Returns compare the result and all bits of `$s0` through `$s7`, `$fp`,
  `$gp`, `$sp` and `$f20` through `$f31`.
- If either version uses VU0, every call, system call, tail call and return
  also compares all of VU0's registers, and each stub replaces them. At
  least one game function leaves its result in one, and no dump says which
  ones matter. So a near miss must leave the same values behind, scratch
  registers included. The compiler
  [picks these registers](compiler-survey.md#evidence), so a near miss that
  differs only in that choice fails the check and stays in assembly. Only the MAC flags and the plain
  status flags may differ, because they describe the latest instruction.
  The sticky status flags and the clip flags are compared.
- VU0's data memory compares like other memory, at the address where the
  EE core sees it. Its hardware control registers (`$vi26` up, and the
  VU1 state that `bc2t` tests) compare like hardware accesses.
- Every event compares the bytes written so far and the sets of read and
  write addresses and widths since the last event. Repeated accesses of
  the same width to the same address count once within a set. Order within
  a set and overwritten intermediate values can therefore escape detection.
  Reads in the unit's `.rodata` ranges are omitted from the sets so constants
  and jump tables may move. The loaded values still affect execution.
- Private stack storage starts at zero and stays private from the lowest
  stack pointer reached up to the entry stack pointer. A register pointing
  into that frame compares as a frame address, so passing the wrong local
  can go unnoticed. Outgoing stack arguments compare byte for byte from
  the current stack pointer.

### Inputs and coverage

`config/behaviour.toml` gives the initial stack pointer, heap and hardware
ranges, return address outside code, minimum compared inputs, maximum
attempts and per-run instruction budget. Each setting needs a reason.
The executable supplies `$gp` and read-only memory. Input zero also uses
the initial writable sections. The candidate overlays only its compiled
code and `.rodata`. Both versions start with the same writable memory,
including local statics and their guards. Other memory comes from a seed
and aligned word address, so access order cannot affect it.

Both runs start with the same generated registers. The generator mixes
small integers, boundary values, float patterns, instruction immediates
and aligned heap pointers. One word in eight is a word-aligned value that either
function builds from a `lui` and a low half, mostly program addresses. A walk over a
circular list ends only when a link holds the address of the list's head.
When a comparison uses a generated value, the
checker can try that register, memory word, stub result or hardware read
with the other operand and its neighbours. Inputs that reach new code
supply these variations, interleaved with fresh seeds.

Products of random words mostly leave the range of a float, which hides a
wrong operand. For functions that use VU0, every other seed fills three
words in four with numbers between 1/256 and 256.

An address error, a [result outside the model](#vu0) or an exhausted step
budget on just one side fails. If both runs end abnormally the input
contributes no coverage. A failed search reports how many inputs were
dropped and the commonest reason. The checker
requires full instruction coverage apart from untargeted alignment padding,
and the minimum number of compared inputs, within the attempt limit.
Missing instructions are reported by offset from each start. One kind may
stay unreached: the `break 7` that GCC emits with a division by a
variable, for a zero divisor. The source may already exclude zero. The
checker looks for one until the attempt limit, then accepts the traps if
nothing else is missing and both versions have the same number. Instruction
coverage cannot prove that every path, alias or argument combination works.
Review the source even when the check passes.

### The interpreter

`tools/r5900.py` executes EE user code with branch delay slots, 128-bit
registers, both integer pipelines, MMI, COP1 and VU0's macro instructions
(COP2, in `tools/vu0.py`). It refuses COP0, the calls that start a VU0
microprogram and reserved encodings. The caller supplies instruction
fetch, data memory, a comparison callback and VU0's hardware registers.

The FPU uses integer arithmetic, treats exponent 255 as finite and flushes
exponent zero to signed zero. The model keeps one guard bit when aligning
an addition, truncates toward zero and rounds the product separately in
multiply-adds. It does not model circuit-specific last-bit errors.

#### VU0

`vcallms` and `vcallmsr` start a microprogram, whose code is outside the
function. The game code has neither, so the check refuses them. All other
macro instructions run, with the FPU's arithmetic and these differences:

- A product too large for a float decides a multiply-add by itself. One too
  small counts as zero and sets only the sticky underflow flag.
- `vmax`, `vmini`, `vabs` and `vmove` copy bits, denormals included, and
  change no flags.
- Q arrives 7 instructions after `vdiv` or `vsqrt` and 13 after `vrsqrt`.
  `vwaitq` waits for it. The MAC, status and clip flags arrive after 4. An
  earlier read depends on timing we do not model, so it ends the run
  abnormally instead of guessing. This finds a near miss that lost its
  `vwaitq`. The count takes one cycle per instruction. Stalls make the real
  wait longer and paired instructions make it shorter.
- VU0 sees VU1's registers above its own data memory. Such an access also
  ends the run abnormally.
- The interlock bit of a transfer waits for a microprogram, so it has no
  effect here. A near miss that differs only in that bit passes.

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
`NONMATCHING` compile. The project shows each text piece of the normal build.
Run `check_matches.py` for the near-miss compile.
For a single compiler survey case, use
`tools/compiler_id/run.py --diff <compiler> <case> --flags=-Os`.
