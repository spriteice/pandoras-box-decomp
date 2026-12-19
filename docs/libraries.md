# Identifying library objects

The library region runs from `0x26B6D0` to the end of `.text` at `0x29BBA4`
exclusive. The EE code of 989snd occupies the first part, ending where
libmpeg's `mpeg.o` starts at `0x26F228`. The game links Sony
Runtime Library 3.0.0 and 3.0.1 components. Objects in other releases
can still be identical. The [compiler survey](compiler-survey.md#the-library-region)
gives the compiler of each module group, in `config/library_compilers.toml`.

## Run on the PC

In the distro, from the worktree root, use the verified executable under
`disc/`, a clean split and current [split records](matching.md#match-records).
Identification builds the [reference map](refmap.md) in memory. Set
`GOW_SDK_LIBS` to one or more `RELEASE=FOLDER` entries separated by the
platform's path separator (`:` in the distro). Use short public release
labels. Replace the example folders with the local directories.

```sh
export GOW_SDK_LIBS='3.0.3=/path/to/lib303:2.5=/path/to/lib25'
sh tools/limit.sh python3 tools/libid.py
```

The tool recursively reads every `.a` and `.o` in these directories.
It accepts System V/GNU archives of little-endian MIPS ELF32 relocatable
objects. The module is the filename stem of the archive or bare object.
An absent variable disables discovery. The tool never copies SDK files,
code, listings or data into the repository or reports. Outputs contain
only identification metadata such as names, release labels, addresses,
sizes, counts and diagnostics. Folder paths stay out of generated files.

Read the reports in the ignored `build/libid/` directory before writing.
Use `--verbose` to print the full reports as well as totals.

- `units.txt` gives ranges, candidates, releases, proven data bases and
  accepted/total counts for partial units.
- `functions.txt` marks splits in whole units and accepted functions of
  partial units `exact`. Other starts, including gaps within partial units,
  get the best qualifying `near` lead or `unknown`. A dash means no name.
- `findings.txt` lists rejections, conflicts, skipped sections, omissions,
  split disagreements and uncovered ranges. It summarises contained and
  ambiguous placements per object and gives one best near lead per start.

## Identification rules

The search uses the `[library]` range in `config/regions.toml`. It compares
the entire input `.text` at each possible instruction address satisfying
the section alignment. An index on the rarest unmasked word narrows the
search. With no fixed word it checks all aligned positions. Empty text
counts as data only and earns no placement.

| MIPS text relocation | Bits ignored in the initial comparison |
|---|---|
| `R_MIPS_26` | low 26 |
| `R_MIPS_HI16`, `R_MIPS_LO16`, `R_MIPS_GPREL16`, `R_MIPS_LITERAL` | low 16 |
| `R_MIPS_32` | whole word |

An unsupported text relocation skips the object. The second pass recovers
symbol addresses from the linked fields and object addends. It pairs high
and signed low halves in relocation order, checks shared low halves, and
reads the executable's GP from `.reginfo`. Unresolved halves fail. Local
jumps must reach the placed offset. Every reference to an input section
must give the same aligned base, with the entire range inside the matching
output section. Only `.data`, `.rodata` (including input `.rdata`), `.bss`,
`.sdata` and `.sbss` can earn data ranges. These ranges are inferred from
text references. Their contents have no byte-match claim.

Settle verified objects in this order.

1. Merge equal ranges with identical masked code and masks. Keep only data
   ranges and names at each offset shared by all candidates and releases.
2. Discard placements strictly contained in a longer, uniquely placed
   object. Repeat until no further placements become unique.
3. Remove members still matching multiple starts and units without an
   external reference. Reject both sides of any remaining overlap.
4. For a disputed global binding, keep variants agreeing with the longest
   placement in words. A tie between addresses rejects all bindings for
   that name. Release counts add no weight.
5. Below eight words, require all surviving candidates to give the same
   names at every function offset.

Every whole or partial unit needs an outside reference to the exact address
of a global it defines. Calls, tail calls, function addresses, data pointers,
vtable slots, data reads, writes and address loads count, as does the ELF
entry point. Static-only units need a reference to a function. Exclude the
unit's own text and known data, then repeatedly exclude sources in units
rejected for lack of references.

For unplaced objects, search local and global `STT_FUNC` symbols outside
settled ranges with the same masks and text alignment capped at 8 bytes.
Skip compiler markers and names starting with `$` or `.`. A zero size runs
to the next function or section end. Verify only the function's relocations.
A high half paired with a low outside the function stays masked and counts
toward `unverified HI16`. A low half whose high half is outside the function,
and whose address nothing inside the function gives, stays masked and counts
toward `unverified LO16`. Internal jumps must stay in the function. Calls to
siblings may move. Data bases remain unknown. Weigh a referenced function
against whole objects and other functions by its own matched words.

Require a unique address and no competing name there. Functions shorter
than eight instructions can dispute only other short functions. They need
a partner from the same object in symbol order, spanning at most 125% of
its text size together. Combine accepted functions by module and member
across releases. Omit a name placed at different addresses. For each merged
object keep the heaviest set of functions, by matched words, that spans at
most 125% of its largest text size and crosses no whole unit; drop the
others (`dropped functions`). Two different sets of equal weight omit the
object. Recheck the short partners of what is kept. Count distinct names
across the releases that contribute kept functions for the total. Discard
contained partial spans, then reject interleaving spans. For remaining
splits, near leads require equal size and at most a quarter of words
differing after masking. Identical code under different names stays
unknown: in the game, `atof` and `atoff` from the C library are one short
function with two names, and a short unit needs every candidate to agree.
Identification never changes the
[byte-match counts](status.md#progress).

## Write and verify

```sh
sh tools/limit.sh python3 tools/libid.py --write
```

This regenerates `config/libraries.toml` and replaces only the block
between `// begin tools/libid.py` and `// end tools/libid.py` in
`config/symbol_addrs.txt`. Each `[[unit]]` gives a half-open `text` range
and a sorted `candidates` array of inline tables with `module`, `object`
and sorted `releases`. Whole units can include proven data ranges. A unit
with `match = "partial"` spans its first through last accepted functions,
gives `functions = [accepted, total]` and has no data ranges. Each
`[[unknown]]` covers a gap between or outside units.

Existing manual names, duplicate names, aliases and placeholders used
elsewhere in config are left alone. Source that calls a newly named start
by its placeholder (`func_` and the address) must be renamed in the same
change: splat no longer defines the placeholder, so it would not link, and
`--check` refuses it in `src/` and `include/`. Inspect the findings for the reasons.
An old generated name used elsewhere in config cannot be removed while
that dependency remains. Splat sizes include alignment up to the next
recorded or newly named start. A split extending past a unit is a finding
unless only zero words follow the unit up to the next split or region end.

Review new starts before [splitting again](build.md#extract-and-split).
If boundaries change, regenerate the function records from the disc
with `sh tools/limit.sh python3 tools/hash_functions.py --write` and
refresh the [progress table](status.md#progress). Resolve any unit start
still missing from the split before submitting. Run the checks one at a time.

```sh
sh tools/limit.sh python3 tools/libid.py --check
unset GOW_SDK_LIBS
sh tools/limit.sh python3 tools/libid.py --check
```

Both checks validate the schema, ordered disjoint text ranges, gap
coverage, unit and function starts, symbol ownership and split sizes.
With the variable set, the check also repeats identification and compares
both generated outputs. Without it, CI needs neither SDK nor disc and
accepts the initial state with no library file or generated block.
