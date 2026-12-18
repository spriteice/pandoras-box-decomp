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
them unchanged. Never edit them by hand.

On the PC, after a clean split, run these in the distro, one at a time.

```sh
sh tools/limit.sh python3 tools/hash_functions.py --check
sh tools/limit.sh python3 tools/check_matches.py
sh tools/limit.sh python3 tools/check_matches.py --disc
```

- `hash_functions.py --check` verifies the extracted executable and rebuilds
  the records in memory from its `.text`, the split labels and the functions
  in `config/symbol_addrs.txt`. It checks coverage and every record file.
  When a function boundary changes, use `--write` after splitting, review
  the changed ranges and commit the regenerated files.
- `check_matches.py` runs on the PC and in CI. It checks the pinned compiler
  files and compiles every unit with `SKIP_ASM`, which omits assembly includes.
  It places each function at its configured address, applies its relocations
  and adds less than eight bytes of zero padding if needed. A normal function
  must match the recorded size and hash. Unknown relocations and references
  to unsplit data sections fail.
- If a unit or one of its headers mentions `NONMATCHING`, a second compile
  defines it. Functions added by that compile must differ. The check also
  refuses unexpected compiler output and unused warning entries.
- `--disc` compares the placed code directly with the original and reports
  the first differing word offset and count. It also compiles each unit
  with assembly enabled and checks the compiled functions' bytes and
  relocations against the CI compile.

CI proves agreement with the committed records. Only the PC can verify the
records against the disc, check the effect of `SKIP_ASM` and compare the whole
linked executable. A difference alone says nothing about near-miss behaviour.

## Near-miss behaviour check (planned)

A near miss must do what the original does. The check will run each near miss
beside the original in an R5900 (Emotion Engine) interpreter on the PC, with
the same inputs, and fail on a different result or on code the inputs never
ran. No such interpreter exists in the repository yet.

## Diffing

Use `tools/compiler_id/run.py --diff <compiler> <case> --flags=-Os` for one
function. A patched objdiff for humans is planned.
