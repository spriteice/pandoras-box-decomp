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

Today it compares the whole linked executable (`cmp`). A per-function check is
the next step: `tools/compiler_id/run.py` already scores single functions with
relocations masked.

## Match records (planned)

GitHub Actions has no disc, so it cannot compare against the original. To let
CI still refuse a record that no longer holds, the PC's match check will
write one record per function:

- the function's symbol, address, size, unit, compiler and flags;
- the SHA-1 of the original function's bytes with relocated fields masked
  (a hash, never the bytes);
- whether it matched.

CI installs the pinned compilers (they are public), compiles `src/`, masks
the same fields in its own output, and checks each matched record's hash.
A record is never edited by hand.

## Near-miss behaviour check (planned)

A near miss must do what the original does. The check will run each near miss
beside the original in an R5900 (Emotion Engine) interpreter on the PC, with
the same inputs, and fail on a different result or on code the inputs never
ran. No such interpreter exists in the repository yet.

## Diffing

Use `tools/compiler_id/run.py --diff <compiler> <case> --flags=-Os` for one
function. A patched objdiff for humans is planned.
