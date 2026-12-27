# Reference map

Use the map to plan a unit or prepare a brief. Start with adjacent functions
in `functions.txt`. Look for a change in the runs of data, rodata and bss
they use, then follow the inverse references in `data.txt`. Check tables
that refer to the same data even when no function loads it directly. That
helps place data with its unit when splitting the data sections. Follow a
vtable from a suspected constructor to its slots to find related methods.
These are clues to check against the [unit rules](units.md) and compiler
survey. A change in the call graph alone does not establish a boundary.

## Run

After a [clean split](build.md#extract-and-split), run these in the distro
from the worktree root, one at a time.

```sh
sh tools/limit.sh python3 tools/refmap.py
sh tools/limit.sh python3 tools/refmap.py --show NAME_OR_0xADDRESS
sh tools/limit.sh python3 tools/refmap.py --objects
```

The first command writes the map and prints totals and elapsed seconds.
Add `--verbose` to list findings. The other commands rebuild the map in
memory. `--show` prints one block by name or exact start address.
`--objects` needs a [build](build.md#build-and-byte-match). It checks each
function in `build/src/*.cpp.o` against the map by instruction offset,
relocation type and resolved address. It compares direct calls and tail
calls to `R_MIPS_26`, low halves to `R_MIPS_LO16` and symbolic words in
unit data to `R_MIPS_32`. It uses the match
checker's relocation logic and the text markers in `config/toolchain.toml`.
It lists differences, including missing sites and missing compiled functions.
Use the [match checks](matching.md) for byte comparisons.

Findings allow exit status 0. Bad inputs and object differences give status 1.
If starts or sizes disagree, check for stale files in the split and run
`sh tools/limit.sh python3 tools/hash_functions.py --check`.

## Inputs

- The executable under `disc/`, verified against `config/executables.toml`.
  Its ELF headers give the ranges of `.text`, `.data`, `.rodata` and `.bss`.
- All split `asm/**/*.s` files, including `asm/matchings/`. Functions start
  at the first instruction of a `glabel`. Code labels within them get their
  addresses from the next instruction. Data starts at the first addressed
  directive of a `dlabel`. Opaque header and trailer segments also declare
  `.data` but contain only an unaddressed `.incbin`. They are excluded, as is
  padding beyond the ELF section ends.
- `config/SCUS_973.99.yaml` gives the unit data ranges. When splat writes
  the same data in `asm/matchings/<unit>/` and `asm/data/`, the map uses
  the matching file once and checks the standalone copy against it.
  Conflicting copies and data outside the unit's range fail.
- `config/data/*.toml` gives the `.data` and `.rodata` starts and sizes.
  The split gives the `.bss` ranges directly.
- `config/functions/*.toml` supplies the required starts and sizes, including
  alignment. `config/regions.toml` assigns regions by function start.
- `config/symbol_addrs.txt`, `config/undefined_funcs_auto.txt`,
  `config/undefined_syms_auto.txt` and `config/link_symbols.txt` supply
  additional symbol addresses.

## Files and JSON schema

Everything stays in the git-ignored `build/refmap/`. `functions.txt` and
`data.txt` give one block per symbol in address order. Search with
`grep -A 12 '^NAME ' build/refmap/functions.txt`. Empty lists are omitted
in the text. `findings.txt` has one line per finding in the form
`kind address symbol: detail`.

`refmap.json` has four top-level keys. `executable` is the verified SHA-1,
`functions` and `data` are objects keyed by symbol name, and `findings` is
an array. Addresses are strings in `0x%08X` format. Sizes, byte offsets,
counts and zero-based slot numbers are integers. Lists of names contain
each name once. Table entries preserve order and duplicates.

### Function fields

| Fields | Meaning |
|---|---|
| `address`, `size`, `region` | Recorded extent and region name, or null for an unclassified region |
| `file`, `decompiled` | Path relative to `asm/` and a boolean indicating a matchings file |
| `calls`, `tail_calls` | Targets of `jal`, and of `j` to anywhere outside the function (a `j` inside it is a branch) |
| `called_by`, `tail_called_by` | Inverse name lists for known starts |
| `indirect_calls`, `indirect_jumps` | Counts of `jalr` and non-return `jr` instructions |
| `jump_sites` | Array of `{address, table}` for those jumps, with table name or null |
| `references` | Array of `{symbol, offset, address, section, access, count}` grouped by section, target and access |
| `address_taken_by`, `pointed_to_by` | Functions referencing this start and data labels pointing here, respectively |
| `jump_tables`, `vtables` | Referenced jump-table names and an array of `{table, slot}` for vtables pointing here |
| `strings` | Array of `{address, text}` for strings referenced at their own start |

A reference counts each `%lo`, `%gp_rel` or `%got` operand, including its
addend. The symbol and offset identify the enclosing function or data
label. Outside the mapped sections they retain the operand symbol and
addend, with section null. Loads give `read`, stores give `write`, and
address formation gives `address`. Later accesses through registers are
not followed. The map uses spimdisasm's choice of high and low symbols.
Indirect calls remain unresolved. Each indirect jump takes the most recent
unused preceding jump-table reference in the function. This heuristic
does not track registers or control flow.

### Data fields

Each record has `address`, `size`, `section`, `kind`, `referenced_by`
(an array of `{function, access, count}` summed over offsets), `points_to`
(symbols named by words) and `pointed_to_by` (data labels naming it).
Size runs to the next label or section end. In bss the `nonmatching` size
and `.space` must agree with that extent.

| Kind | Content and additional fields |
|---|---|
| `jump_table` | Words naming code labels, then only zero words that stop short of the next label's alignment (at most the section's alignment from the ELF header). `entries` holds `{symbol, address}` targets, `padding` the bytes of zeros after them, and `owner` the single referencing function or null. |
| `vtable` | At least two complete eight-byte slots, each a constant followed by zero or a function start, with at least one function. `entries` holds `{slot, delta, index, function}`. The two signed shorts are low then high half, and a null pointer gives JSON null. |
| `pointer_table` | Other labels containing symbolic words. `pointers` holds `{address, symbol, target}` with word location and resolved destination. |
| `string`, `strings` | One or several `.asciz` directives. `entries` holds `{address, text}` for each, including empty strings. A mixed pointer table can also carry these entries. |
| `data`, `bss` | Other initialized data or reserved storage |

splat keeps the zero words that align the next label inside the label
before them, so a jump table's `padding` may mark where one object's
`.rodata` ends and the next one's starts: a clue for cutting units, not
proof.

Vtables are candidates based on layout. The booleans `interior_null` (null
function between the first and last slots) and `adjusted` (nonzero delta or
index) suggest checking for adjacent tables or multiple inheritance. The
map keeps every slot under the label, including trailing nulls. It cannot
determine which nulls belong to the class or separate an unreferenced
vtable immediately following another under the same label.
The [class tool](classes.md) splits them at the terminating zero slot.
A literal pointer counts only if it reaches a recorded function start.
If splat merged a virtual method into preceding text, verify the entry,
pin it in `config/symbol_addrs.txt`, split again and update the affected
[records](build.md#adding-a-decompiled-function).

## Findings

Each JSON finding has `kind`, `address`, `symbol` and `detail`. The address
is the instruction site for code findings and the table or target address
for table findings.

| Kind | What to investigate |
|---|---|
| `call_nonstart` | A `jal`, or a `j` out of the function, reaches an address with no recorded start. Check for an interior entry label or a merged function. The call retains the operand name. |
| `vtable_nonstart` | An otherwise vtable-shaped run with zero headers and null ends has a method pointer inside text without a function start. The label keeps its data or pointer-table classification. |
| `inside_function` | A reference reaches an interior code address. Check the addend and the split boundary. |
| `outside_sections` | Check for a constant interpreted as a pointer, a section end or a hardware address. |
| `unpaired_hi` | No low half uses that symbol and addend in this function. Inspect spimdisasm's pairing and the boundary. |
| `unmatched_jump` | No jump-table reference precedes the `jr` in its function. Check for a table the rules above do not recognise, a transfer through a register unrelated to a switch, or handwritten code. |
| `table_owners` | No function or several functions reference the table. Check for missing references or sharing before assigning it to a unit. |
| `table_target` | A table target lies outside a referencing function. Inspect the target and both boundaries. |
