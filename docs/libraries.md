# Identifying library objects

The first EE function of 989snd at `0x26B6D0` starts the library region.
It runs to the end of `.text` at `0x29BBA4` exclusive. The game links Sony
Runtime Library 3.0.0 and 3.0.1 components. Objects in other releases
can still be identical. The [compiler survey](compiler-survey.md) for
this region is pending.

## Run on the PC

In the distro, from the worktree root, use the verified executable under
`disc/` and current [split records](matching.md#match-records). Set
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

- `units.txt` gives each placed text range, module, member, all matching
  releases and proven data bases.
- `functions.txt` gives each recorded start and size. A split function
  wholly inside a placed object is `exact`. Other rows show the closest
  qualifying `near` lead or `unknown`. A dash means no name is known.
- `findings.txt` lists rejections, conflicts, skipped sections, omitted
  names, disagreements between splat and object starts, every near lead
  with its differing word count, and uncovered ranges with their starts.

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

A member matching several locations remains ambiguous. Overlapping
candidates conflict. For the remaining candidates, references and known
definitions of a global name must agree across placements. Conflicts
leave the affected candidates unplaced. Releases matching the same
module, member and range all appear in the result. Only function symbols
and data ranges shared by those releases are used.

For each unplaced variant, compare local and global `STT_FUNC` symbols
against split functions of the same size with the same masks. Skip compiler
markers and names beginning with `$` or `.`. A zero size runs to the next
function start or section end. At most one quarter of words may differ.
Even a zero-difference function in an unplaced object is only a lead.
Only whole-object placements supply names. Identification never changes
the [byte-match counts](status.md#progress).

## Write and verify

```sh
sh tools/limit.sh python3 tools/libid.py --write
```

This regenerates `config/libraries.toml` and replaces only the block
between `// begin tools/libid.py` and `// end tools/libid.py` in
`config/symbol_addrs.txt`. Each `[[unit]]` gives a half-open text range
and any proven data ranges. Each `[[unknown]]` covers a remaining gap,
including near leads. Unit comments in the symbol block associate names
with their owning ranges.

Existing manual names, duplicate names, aliases and placeholders used
elsewhere in config are left alone. Inspect the findings for the reasons.
An old generated name used elsewhere in config cannot be removed while
that dependency remains. Splat sizes include alignment up to the next
recorded or newly named start.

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
