# Units

A unit is one translation unit of the original: a run of `.text` with the
data, rodata and bss it owns, built by one compiler with one set of flags.
The split is described by `config/SCUS_973.99.yaml` (splat) and named by
`config/symbol_addrs.txt`.

## Where it stands

- The executable splits and relinks byte-identical.
- Most of `.text` is assembly. Seven `cpp` segments each hold one decompiled
  function. Three carry switch tables in `.rodata`. The real translation-unit
  boundaries are still unknown.
- Assembly holds the rest of `.rodata` and all of `.data` and `.bss`.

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
- Cut the [library region](libraries.md) at module boundaries, starting
  with the first EE function of 989snd at `0x26B6D0`. Name SDK library
  code from the person's own archives. The game links versions 3.0.0
  and 3.0.1, so even 3.0.3 may differ. Build each module group with the
  compiler of its [survey rule](compiler-survey.md#the-library-region).
- Record ties and the survey's counts in a comment above the unit in the
  splat config.

## Splat segments

A `cpp` entry runs from the first function's start to the next unit's
start, including any alignment padding. In the same list of subsegments,
use `.rodata` or `.data` with the **same name** to link that section of the
compiled object. Plain `rodata` and `data` entries link assembly. Give each
assembly piece its own name. A unit can have at most one entry for each
section. Offsets in the list are file offsets. Subtract the code segment's
`start` and add its `vram` to get the address.

Each range ends at the next entry or the end of its ELF section, whichever
comes first. Include the zeros that align the following block. A shorter
compiled data section may leave fewer than 16 bytes of padding, and the
gap must be smaller than the alignment of the end address. The limit is
the largest input alignment measured on SN objects, including the switch
tables. Both match checks compare the zeros too.

## Vtables

The [class map](classes.md) finds 543 labels containing 545 tables in
`.rodata`, from `0x002B85E8` to `0x002C3D80` exclusive. There are small
interruptions for strings, pointers and other constants. Every table
has a null RTTI pointer and one zero terminator. Four use negative
adjustments. All referencing functions start before the first EE
function of 989snd.
By lowest referencing function address, consecutive labels descend 358
times, ascend 116 times and tie 68 times. This ordering alone cannot
assign tables to units.

Check the object that defines the class's first non-inline virtual method.
With the game flags, SN ee-gcc 2.95.3 build 136 emitted the weak `_vt$...`
symbol there in `.gnu.linkonce.d._vt$...`. The separate constructor object
had an undefined reference to it, even though it defined a later virtual.

With only inline virtuals, the out-of-line constructor's object emitted the
table. With an inline constructor too, two files constructing instances
each emitted a weak copy. Inspect the objects before assigning ownership.
These link-once sections and per-unit `.bss` are still unsupported by the
match checks.

Where the game's tables came from is not settled. What is known:

- With `-fno-weak`, the probe's tables are globals in the object's own
  `.rodata`, in reverse definition order, beside its other constants.
  The game's tables are not beside each unit's constants: they form one
  block after the last game constant and before the library region's.
- With the default weak tables, every table is a separate link-once
  section, which a linker places by its own rule. The game's single block
  is consistent with that, but no linker or script on the PC has been
  shown to produce it.
- The RTTI slot is null in every game table, so the game was built with
  RTTI off ([compiler-survey.md](compiler-survey.md#vtables-and-rtti)).

Settle the placement before a unit links a table from its own object.
