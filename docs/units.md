# Units

A unit is one translation unit of the original: a run of `.text` with the
data, rodata and bss it owns, built by one compiler with one set of flags.
The split is described by `config/SCUS_973.99.yaml` (splat) and named by
`config/symbol_addrs.txt`.

## Where it stands

- The executable splits and relinks byte-identical.
- `.text` is mostly a few large assembly segments (the biggest is about
  18 MB of assembly); `.data` and `.rodata` are one segment each.
- Four `cpp` segments hold one decompiled function each (`stdDynaStringDB`,
  `sys`, `vid`, `wadContext`). They are single functions, not the real
  source files, because translation-unit boundaries are not known yet.

## Rules for cutting

- Cut where something shows a boundary: the code's references move to
  another block of data, rodata or bss, or one compiler or setting builds a
  run another cannot. Never cut one function off so that a tie falls to the
  default compiler.
- Survey a stretch as one unit first, then split only where the survey shows
  it. A text-only run with no data of its own stays one unit.
- A function that keeps a value in a register across a call can only do so
  inside one file: a near miss caused by a split is usually a wrong split.
- Text starts are 8-aligned in this game (GCC's function alignment), but a
  padded branch target is not a boundary. Data starts are aligned too.
- Data that only other units' tables read still belongs to some unit: find
  what it is and give it to the right one before cutting.
- Cut the library region at module boundaries, and name SDK library code from
  the person's own SDK. The game links SDK 3.0 libraries; the person's SDK is
  3.0.3, so expect differences when naming.
- Record ties and the survey's counts in a comment above the unit in the
  splat config.

## Splat segments

- A `cpp` segment runs from the function's start to the next function's
  start, so the alignment padding after it is covered.
- Until `.rodata` and `.data` are split with the code, a unit whose functions
  have jump tables, float constants in `.rodata`, or vtables cannot be built
  from source.
