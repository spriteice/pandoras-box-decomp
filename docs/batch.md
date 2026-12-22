# Pick a batch

Start from a [clean split](build.md#extract-and-split). The picker needs
the verified executable, the split and the game compiler. Run one command
at a time from the worktree root in the distro.

```sh
sh tools/limit.sh python3 tools/batch.py
sh tools/limit.sh python3 tools/batch.py --around NAME_OR_0xADDRESS
sh tools/limit.sh python3 tools/batch.py --list
```

The first command writes the best batch. `--list` shows ten starting
pieces in rank order and writes no batch. Use the printed `--around`
argument to pick one. It accepts a function name or exact start address.
A finished or blocked function still gives a position. For an inline
function the command lists its callers and stops. Pick a caller instead.

`--functions N` and `--instructions N` override the limits for one run.
`--no-draft` skips m2c.

## What is not picked

The [reference map](refmap.md) identifies functions built from source.
The match checker's `NONMATCHING` compile finds near misses that still
have assembly ranges. Both count as done for picking.

[batch.toml](../config/batch.toml) gives each limit and block a reason.
Remove a block when its restriction is lifted.

- A function that would [emit a vtable](units.md#vtables) waits for
  table placement. Use slot order for declarations. If there is no
  ordinary virtual added or overridden, block every reference. The same
  applies to a secondary without a known primary.
- COP2 waits for the behaviour check. Handwritten assembly, COP0 and
  reserved instructions need separate review.
- The initialiser and its stub depend on global objects across the unit.
- A fragment has no caller, address use or vtable entry. Its last
  non-nop instruction falls through and is outside a delay slot.
  These are the bare runs of instruction and nop pairs.
  We have no C++ that makes them.

## How functions stay together

The game is [one unit](units.md). Pieces guide the pick. They tell us
nothing certain about where an included file ended.

Count ordinary functions by address before the initialiser, including
blocked ones. Tie consecutive members of a class within the span. Count
its own virtuals, constructors and destructors. Tie all ordinary users
of a `.data` or `.bss` label if they fit within the span. Do the same
for a function and its ordinary callers. Each tie includes the positions
between its ends. Merge overlapping ties. A single position can be a piece.

Start at each piece with work left. Visit functions in address order,
taking callees in the piece before their callers. Use address order
inside a cycle. Bring in inline functions recursively just before the
first function that needs them: one that calls them, takes their address,
uses a pointer table that holds them or emits a vtable with them in its
slots. Most are reached only through a vtable, so they wait for that
block. Inline functions count against both limits and never go alone.
The first function always goes in with its inline functions, even above a
limit. Stop before the next group that would exceed either limit.

When a piece fits, try the nearest available piece on each side within
the span. Prefer more shared classes, data labels and calls in either
direction. Prefer the following piece on a tie.

Rank by fewest distinct unresolved game callees, then most distinct
outside callers, then lowest address. A game callee outside the batch
is unresolved until the source has it, matched or as a near miss.
Library and startup calls do not count.

## Read the folder

The command replaces `build/batch/XXXXXXXX/` for the first function in
writing order. Keep everything there. The files derive from the disc.

- Read `map.txt` for the writing order, loop clues, shared labels,
  [classes](classes.md), outside calls and full reference blocks. Gaps
  cover the ordinary address range. Inline callees can lie far away.
  Check the [alignment rule](compiler-survey.md#branch-target-alignment)
  before writing a loop.
- `functions.s` keeps the original assembly lines in that order, then
  the referenced rodata and data. It is also the input to m2c.
- Use `draft.cpp` to look for control flow and field offsets. Check
  both against the assembly and callers. Write fresh source following
  [contributing.md](contributing.md). Never commit the draft or copy
  its casts and jumps. The map points to each line with `M2C_ERROR`.
  Check those operations and register values by hand. Only a named
  decompilation failure counts as a failed draft.

[Setup](build.md#one-time-setup) installs m2c outside the repository.
Both setup and the picker check its commit and refuse changed, extra
or ignored files. Run setup again to replace a changed copy.
