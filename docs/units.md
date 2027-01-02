# Units

A unit is one translation unit of the original: a run of `.text` with the
data, rodata and bss it owns, built by one compiler with one set of flags.
**The whole game is one unit**; the startup object and the libraries around
it are separate.
The split is described by `config/SCUS_973.99.yaml` (splat) and named by
`config/symbol_addrs.txt`.

## Where it stands

- The executable splits and relinks byte-identical.
- `src/game.cpp` includes 73 parts. Its one object supplies 186
  `cpp` ranges and 115 `.rodata` ranges with 20 jump tables, 74 vtables,
  120 non-empty strings, two empty strings and five other constants.
  Three `.data` ranges hold three local statics for clip properties,
  the name table for boolean settings and four sine coefficients.
  One `.bss` range holds the clip property text buffer, two prefix lengths
  and their guards.
- `src/game/soundBank.cpp` supplies 58 functions in four ordinary ranges.
  They cover banks, driver files, sound references, playing sounds, group
  fades, the sound server, its manager and its group. The inline block adds four
  constructors for a sound link and the server's three lists, plus the
  manager's destructor. The same source supplies three vtables, the sound
  server's update jump table, two bank name strings and six setting names.
- `src/game/sphereList.cpp` supplies the constructor, destructor, clear and
  append for the lists used by collision and lights. The three searches are
  near misses.
- `src/game/stdDynaStringDB.cpp` supplies 25 functions in one ordinary range.
  They cover both string hashes, the global database, the stack of databases
  in use and the entries. The database looks up, adds and removes entries by
  name or hash. The last three functions set up the tree node pool, allocate
  a node and free one. The source also supplies the heap name "RB NODE Heap".
  The inline block adds the implicit constructor of the database.
- `src/game/stdTree.cpp` supplies both rotations of the red-black tree,
  search by key, subtree deletion, insertion, removal and both recoloring
  routines. These nine functions share a range with the string database.
  Removing a leaf frees it. For a node with children, removal copies the
  replacement's value and key into the node and frees the replacement.
  A duplicate key leaves the new node unlinked, and the caller still gets it.
  The inline block adds the node constructor and the two methods that set
  the color. The top bit of the value marks a red node. Empty links point
  to a shared black node. The registry destructor inlines the tree
  destructor, which deletes the nodes if the root is set.
- `src/game/wadEntry.cpp` supplies five wad entry handlers. They find or
  create item headers, append them to the current record and manage the
  record and server stacks. They share a range with the list pools.
  The inline block adds the constructor of `ItemHeaderListBase`.
- `src/game/listPool.cpp` supplies six functions for lists of item headers.
  A head and a node each take 12 bytes. The head stores a pool pointer
  where a node stores the header pointer. The head's pool is selected
  before taking or freeing nodes. For the head itself, allocation and
  release each look up the pool again.
- `src/game/serverFactory.cpp` supplies slot 19 of the type 5 server and
  its jump table. It creates servers for 24 types. The inline block adds
  34 functions for the groups and their bases.
- `src/game/frame.cpp` supplies seven functions that start and end a frame:
  the updates of the type 10 and type 11 servers, the wait for the vertical blank,
  the flip and the callback after it. The inline block adds the two servers'
  destructors and twelve default methods of `CountingServer`.
- `src/game/serverTable.cpp` supplies ten functions in one ordinary range. They
  fill the server table with its root, look up data by name or hash, and run the
  server update of a frame. The inline block adds seven methods of the root.
- `src/game/sys.cpp` supplies four functions in one ordinary range: boot,
  shutdown, the step of a frame and the main loop.
- `src/game/file.cpp` supplies 18 functions in four ordinary ranges.
  They build paths, open and read files through the sound driver and
  read and write files in memory. The inline block adds the memory file's
  destructor. Its constructor in `file.h` is inlined in both settings loaders.
- `src/game/vibration.cpp` supplies six functions and two jump tables.
  The tables select a motor waveform and a stage of the second motor's envelope.
- `src/game/actionMap.cpp` supplies the constructor, destructor, configuration
  setter and update of the pad's action map. It shares a range with vibration.
- `src/game/iop.cpp` supplies the module loader and I/O processor startup.
  It also supplies the module path format, image name and disc error string.
- `src/game/pad.cpp` supplies 14 functions in two ranges. They start and
  stop the pad library, construct the pads and sticks, open, reset, read
  and disconnect the pads, and set individual values. They also track
  buttons, test sequences and smooth the stick axes.
- `src/game/wadBuffer.cpp` supplies 14 functions in one range shared with
  the pads. They build wad entries in memory for materials, servers and
  server groups. They fill in the payload size and call the type's handler.
  For engine servers they overwrite the start of the name with the size
  and call the servers directly. At startup they add 32 servers, seven
  default item servers and the materials "stencil" and "trail1". The source
  supplies 46 strings, including two material names shared with assembly.
- `src/game/timeStep.cpp` has one near miss. It reads timer 0 twice and
  uses the first reading to measure the frame. The second starts the next
  interval. It stores the frame length in seconds and a scaled copy.
- `src/game/setting.cpp` supplies 29 functions in eight ordinary ranges.
  They start the settings system, find groups and entries by path, create
  settings, read and write bit fields, transfer strings and load saved
  settings by name. The inline block adds 63 functions for the base and
  nine derived classes. The source supplies their ten vtables, "TWK_%s",
  the heap name "VFS" and the boolean name table with its strings "FALSE"
  and "TRUE". The root path "/" is shared with `scriptPlayer.cpp`.
- `src/game/sharedPool.cpp` supplies four functions and the tables of item
  sizes and counts. The first request that fits creates all twelve pools.
  Each request takes the smallest size that fits.
- `src/game/settingEntry.cpp` supplies two wad handlers. Type 0x72 gives
  data for a numbered instance. Type 0x71 loads settings and keeps a copy
  in the database if the load fails.
- `src/game/wadLists.cpp` supplies six functions. They select the pools,
  add and remove groups and registry and instance pairs, and destroy the
  lists. The destructor deletes the groups before releasing the instances.
- `src/game/Class_002C0380.cpp` supplies five functions for a stream that
  loads settings from a file. It reads an optional version header and
  refills half of a shared buffer at a time. The inline block adds its
  destructor. The source also supplies the vtable and the buffer error text.
- `src/game/Class_002C03D0.cpp` supplies fourteen functions for groups of settings.
  They make a pool for each of the eight array sizes, add, remove and delete
  entries and free the array. A full array moves to the next size, from 4 up to
  650 entries. They also create child groups, find an entry's index and load
  instances by path. The name search wraps once. The file loader reads each value into
  the scratchpad. It tries the next entry first, then searches the group by
  hash. The source supplies the payload size jump table and the number
  format "%d". It shares "/" and ".." with `scriptPlayer.cpp`.
  The inline block adds the group destructor, `operator delete`, the walk
  that marks a group and all its parents as changed, three group virtuals
  and the three virtuals of the scratchpad stream. Both vtables link from source.
- `src/game/Class_002C0430.cpp` calls a settings entry's function with its
  three saved arguments. A global points to the entry during the call.
- `src/game/Class_002C0458.cpp` supplies five functions for the base of settings
  and groups in two ordinary ranges: both constructors, the destructor and the
  two methods that set the name's hash. The source also supplies the vtable.
- `src/game/settingCursor.cpp` supplies fourteen functions in four ranges.
  They set the root, enter groups and look up paths. Two restore the previous
  group after finding or creating a child. Another leaves the cursor at the
  group searched. The setup function supplies the string "/System".
  The last three test for an instance, retain it for a wad and copy its
  data into pooled storage.
- `src/game/instanceSettings.cpp` supplies 24 functions in four ordinary
  ranges. The first fifteen set up the node pool, bind shared settings to
  one instance, clear the list, add settings and manage a group's own
  entries. The fourth is empty. Nine more that add a setting are near misses.
  The next eight destroy the registry, set up "/TweakTemplates", create or
  load an instance, find it by name hash or number and remove it. They
  supply the parent path and four formats. The last uses a sample instance
  to add the setting for its name hash. The registry constructor is a near
  miss. Its two setting names still link from assembly.
  The inline block adds the node constructor, the list destructor and slot 3,
  the instance group destructor, slots 6 and 8, the load callback and
  `operator delete`. It also holds the destructor of the group for one type
  and the two destructors of the callback entry and its base. The instance
  base adds its destructor, slot 2 and an empty `operator delete`.
- `src/game/vidStart.cpp` supplies eight functions in two ordinary ranges.
  The first has the GS FINISH and vertical blank handlers and the functions
  that install and remove them. The second starts video and changes the
  display mode. It shares this range with `func_00183150.cpp`, which gives
  the bytes per pixel, and `vid.cpp`. The inline block adds
  the callback that ends an unchained packet with a DMA return tag.
- `src/game/vid.cpp` supplies thirteen functions in the same range.
  The first three apply the mode, lay out the drawing, depth and display
  buffers, reset the GS and shut video down. `func_00183360` programs the
  display for `vid::Flip`. In field mode it blends adjacent lines using both
  read circuits. The rest are the frame count update, six mode setters and
  `vid::WaitForDMAComplete`.
- `src/game/vu0Upload.cpp` sends a program and data to VU0 through VIF0
  and waits for DMA. The chain stays in assembly.
- `src/game/mathFunctions.cpp` supplies 26 functions in the video range.
  Four approximate sine, cosine or both. Six give the sign of a float, the
  angle of a direction, three inverse trigonometric functions and a cube root.
  The next four construct a quaternion from rotation rows, blend two
  quaternions, generate a random float and construct a random vector.
  Five rotate matrices about X, Y and Z separately or in sequence. One
  builds a rotation about a unit axis. An eight-way switch writes just the
  rotation rows, skipping zero angles. The next three transpose a matrix,
  build a look-at view and its optional inverse, and rebuild perpendicular
  axes from the first two rows. The last two invert a rigid transform by
  transposing its rotation or an affine transform by cofactors. The source
  also supplies the rotation jump table and the four sine coefficients.
- `src/game/instanceSettingInline.cpp` supplies `GetFloat` for a fraction in
  16 bits and for a signed char. Only `func_001813B0` and `func_00181C18`
  create these settings. Both are near misses. Defining `GetFloat` outside
  each class makes the normal build emit both vtables. The inline block
  adds four more methods for the fraction and six for the signed char
  from `setting.h`.
- `src/game/namedSetting.cpp` supplies two constructors for a short with
  named values and one for a signed char with named values. They follow
  the other ordinary functions. The inline block adds five methods per
  class from `setting.h`, which also supplies both vtables.
- Assembly supplies the rest of the code and data.

| Unit | Range | What it is |
|---|---|---|
| Startup object | `0x100000`-`0x100200` | `_start`, `_exit`, the thread's root function, eight nops |
| The game | `0x100200`-`0x26B6D0` | One C++ translation unit |
| Libraries | `0x26B6D0`-`0x29BBA4` | [Many objects](libraries.md) |

## The game is one translation unit

The game was compiled from one source file that included the others. The
compiler saw every string, class and global object of the game at once, and
the layout shows it.

- **One static-initialisation function.** GCC 2.95 gives each translation
  unit with global objects to construct one such function, and one stub
  `_GLOBAL_$I$...` that calls it. The game has one of each, `0x2345E0` and
  `0x26B6B0`, and the constructor table holds only that stub and libsn's.
  The function touches 162 labels in `.data` and `.bss`, used by code from
  `0x111760` to the end of the ordinary code. 102 of them have all their
  other users close together, and it reaches those in the order of that
  code, with 14 steps back.
- **One block of inline functions.** The compiler emits the inline functions
  it could not inline, implicit destructors and template code at the end of
  the unit, between the initialiser and its stub. The 1,956 functions there
  include methods of 280 vtables whose other methods lie across the whole
  range, from `0x1063D8` on. The stub is the last function of the game.
- **One block of vtables** after all the game's constants. Several units
  would each leave their vtables behind their own constants.
- **One string pool.** None of the 1,217 non-empty string literals the
  split finds occurs twice. 89 are used by several functions, up to 1.1 MB
  apart. By address, they follow their first users in the ordinary code,
  with 13 steps back in 993.
- **No object boundary in `.rodata`.** All 85 jump tables come in the order
  of their functions. No gap before other data is wider than its own
  alignment needs, which the 16-byte alignment of an object with a jump
  table would cause about half the time.

The start is less certain than the rest. The vtable block proves the unit
from `0x1063D8` on. Before that, the first jump table in `.rodata`, owned by
`func_00100EA8`, follows a constant that 21 later functions and the
initialiser read, and nothing shows a second unit.

To check these, use [`refmap.py --show`](refmap.md) on the two functions and
the constructor table at `0x2A616C`.

What follows from it:

- The order of definitions inside the unit is the order of the source, but
  the names and boundaries of the included files are not recorded. Classes
  and data suggest where some files met. Such a guess is not a unit, and the
  splat config does not record one.
- A piece compiled on its own cannot give the final layout: it repeats
  strings that an earlier piece owns, and it emits its own vtables and inline
  functions. The finished game must build as one translation unit.
- Two functions anywhere in the game can share a static object, a string or
  an inline function.

## Leftovers of unused functions

245 short runs in the game have no caller and no address use, and their last
instruction falls through to a `nop`. In four, at `0x13F538`, `0x13F6A8`,
`0x17B0C0` and `0x241AE0`, that instruction is a `nop` itself, which was a delay slot. Each instruction and `nop` pair is the
end of an unused function with an odd number of instructions. The linker
removed the function in steps of 8 bytes and left its last instruction with
the alignment `nop`. Six libkernl objects show this for 96 functions, by
comparison with the SDK's archives. For the game it is inferred from the
same shape. Nothing else is left of those functions, so the runs stay in
assembly.

A run can hide the start of the function after it, because splat takes both
as one. `config/symbol_addrs.txt` pins the three such starts still in assembly.

## Dropped functions

The compiler can write out a function that nothing uses. The original's
linker removed such functions. GNU ld keeps every byte of an object, so the
cutter leaves them out. Each one is listed under its unit in
`config/units.toml`:

```toml
[[game.dropped]]
function = "<mangled name>"
why = "<why the compiler writes it out and what shows the game lacks it>"
```

The known cause is a class's inline constructor. Build 136 writes it out when
the unit defines the class's first ordinary virtual, called or not. It does the
same with an inline method that is not virtual. If such a method is a helper of
ours, make it a free function instead of listing it (`ContextServerOf` in
`include/game/serverContext.h`). An inline `operator new` or `operator delete`
can belong to a base class instead. For a base whose own virtuals are all
inline or pure, the compiler writes out only what is used
(`Class_002BDD10` in `include/game/ballHull.h`). The same holds for a base without
virtual functions (`SettingFields` in `include/game/setting.h`).

- **(checked)** `tools/unit_pieces.py` drops a listed function only if no
  code or data in the object refers to it, itself included. It refuses every
  function that has no address and is not listed, and a listed one that has
  an address in `config/symbol_addrs.txt`. The byte match, the match checks
  and the near-miss check all take their pieces from it.
- **(checked)** `unit_pieces.py --check` refuses the entry if the original
  has the same code anywhere in `.text`. That needs the disc, so CI cannot
  tell. Then find who uses the function there and give it its address.
- **(checked)** `tools/check_matches.py` refuses an entry that neither the
  normal nor the `NONMATCHING` compile of the unit writes out.
- Constants of a dropped function stay, as unused constants. They must match
  the disc like any other.
- A [leftover](#leftovers-of-unused-functions) in the game is not needed as
  proof, because a function with an even number of instructions leaves none.
- These checks cannot tell a wrong body from a dropped one. Before listing a
  function, show that the code it was inlined into matches.

## Rules for cutting

These apply to the library region and to any other object boundary. In the
game, a `cpp` segment only marks which functions build from `src/`.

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

A source under `src/` is a unit unless it belongs to another unit's
folder. For example, `src/game/` holds the parts of `src/game.cpp`.
The parent includes each part once.

`config/units.toml` names the units that need cutting. Each `cpp`, `.rodata`,
`.data` or `.bss` entry for one of them names a range as `unit/XXXXXXXX`. The
eight upper-case hex digits give that range's start address. For code and
stored data, the first field in the YAML is a file offset. Subtract the code
segment's `start` and add its `vram` to get the address. A unit may have many
ranges per section. Splat names the text inputs `.cpp.o` and separate data inputs
`.c.o`. It creates no source files.

For `.bss`, give the address directly. Use braces and a dotted type for
a compiled range. Plain `bss` links assembly.

```yaml
      - { type: .bss, vram: 0x2C7200, name: game/002C7200 }
```

For a whole object, give the `cpp` and dotted entries the unit name.
There can be one entry per section. Plain `rodata` and `data` entries
always link assembly.

Each range ends at the next entry or the end of its ELF section, whichever
comes first. Include the zeros that align the following block. A shorter
compiled data section may leave fewer than 16 bytes of padding, and the
gap must be smaller than the alignment of the end address. The limit is
the largest input alignment measured on SN objects, including the switch
tables. Both match checks include the padding.

Within each of `.data` and `.bss`, items must occur in increasing address
order in the compiled object. A different order can mean that declarations
or functions are out of order. The cutter checks before sorting the pieces.
Shared strings in `.rodata` can appear in a different order.

The cutter finds a local static and its guard by the code that refers to
each one. It refuses an unused `.bss` item. There are no bytes on disc to
check a guess based on its predecessor. A near miss can share a static
through a use in the normal compile. The behaviour check refuses writable
items with unknown addresses because it compares the addresses of stores.

The shared global initialiser and its stub still need all global objects
in source. Common symbols have no fixed section offset. The checks refuse
those symbols and relocations inside `.bss`. Other allocated sections such
as `.sbss` and link-once sections have no range in the split.

## Vtables

The [class map](classes.md) finds 544 labels containing 545 tables in
`.rodata`, from `0x002B85E8` to `0x002C3D80` exclusive. There are small
interruptions for strings, pointers and other constants. Every table
has a null RTTI pointer and one zero terminator. Four use negative
adjustments. All referencing functions start before the first EE
function of 989snd.
Code refers to 543 of the labels. By lowest referencing function address,
those labels descend 358 times, ascend 116 times and tie 68 times.
This ordering alone cannot assign tables to units.

With build 136 and the game flags including `-g -fno-rtti`, the object
defining the first non-inline virtual emits the table. A
constructor or destructor that only installs it leaves `_vt$<class>`
undefined. If all the class's own virtuals are inline, every object
referencing the table emits it. We declare methods in slot order, so
the [picker](batch.md) takes the first added or overridden slot in the
ordinary code. Secondary tables belong to the primary's class.

Check the object that defines the class's first non-inline virtual method.
Without `-g`, SN ee-gcc 2.95.3 build 136 emitted the weak `_vt$...`
symbol there in `.gnu.linkonce.d._vt$...`. The separate constructor object
had an undefined reference to it, even though it defined a later virtual.

With only inline virtuals, the out-of-line constructor's object emitted the
table. With an inline constructor too, two files constructing instances
each emitted a weak copy. Inspect the objects before assigning ownership.
The match checks refuse these link-once sections.

The game's tables form one block after its last constant and before the
library region's. **`-g` explains it.** What probes with build 136 at
`-Os -G0 -fno-exceptions -fno-rtti` show:

- By default, inline functions and vtables go to link-once sections and the
  constructor stub directly follows the initialiser. The game has neither.
- With `-g`, build 136 uses no link-once sections. Vtables go to `.rodata`
  after the unit's other constants, and the out-of-line copies of inline
  functions to `.text` between the initialiser and the stub, as in the game.
  `-g2` and `-gstabs` do the same; `-g1` keeps the link-once sections.
- `-fno-weak` alone also moves the vtables, but leaves the inline virtuals of
  a class with a non-inline virtual in link-once sections.
- `-g` does not change the code or `.rodata` of the seven functions in
  `src/`.
- The RTTI slot is null in every game table, so the game was built with
  RTTI off ([compiler-survey.md](compiler-survey.md#vtables-and-rtti)).

spriteice approved `-g` and `-fno-rtti` on 2026-12-22, `-fstrict-aliasing` on
2026-12-24 and `-mvu0-use-vf0-vf31` on 2026-12-25
([the evidence](compiler-survey.md#evidence) for the last two). All four are
in the game flags. `-Wa,-L` keeps local labels so the cutter can find constants, even
unused ones. The linker inputs omit `.mdebug`.

### Linking a vtable from source

A compiled vtable reaches its original address like any other named
constant: the compiler puts it in the unit's one `.rodata`, and the cutter
gives it its own range. It needs no linker rule or further option.
Seventy-four tables link this way, starting with `Class_002BE9F8` (an ordinary
virtual and an inline one), `Class_002C03A8` (a destructor and two pure virtuals), `Class_002C0978`
(the root of all servers, with only pure and inline virtuals),
`Class_002BDAB0` (the script server, which inherits 18 of its 26 slots),
`Class_002BD9D0` (the manager of the script servers), `Class_002C0540` (the
manager of the context servers), `Class_002C0620` (the context server, which
takes 11 slots from its two bases), `Class_002C0480` (the type 1 server
group) with its bases `Class_002C3120` and `Class_002C07E0`, whose own virtuals
are all inline or pure, `Class_002BF448`
and its base `Class_002C2E18` (an array whose only virtual is an inline
destructor). The next five are `Class_002BD8E0` (a file), `Class_002BD8A8` (a
file in memory, derived from it), `Class_002BE810` (a named object, with a
destructor and three pure virtuals), `Class_002BDC50` (the ball hull) and its
base `Class_002BDD10`, whose own virtuals are all inline or pure. Then
come `Class_002BE7D8` (the owner of a growing array), the array `Class_002BE7F0`
with its bases `Class_002C2C48` and `Class_002C2C60`, and the emitter server
`Class_002BE1F0` with its base `Class_002BFC10`. Most slots of the last two are
still in assembly. The next are `Class_002BE110` (the manager of the
emitter servers, which takes one slot still in assembly from its base),
`Class_002BE050` (the emitters' group) and its base `Class_002C2F80`, whose own
virtuals are all inline or pure. The next two are `Class_002BBB08` (the camera
server), which also has the base `Class_002BFC10` and takes 22 of its 26 slots from its
bases, and `Class_002BBA28` (the manager of the camera servers), which shares the base of
`Class_002BE110` and defines three slots and a destructor of its own.
The sound server `Class_002BE470` also derives from `Class_002BFC10` and overrides
7 of 26 slots. Its manager `Class_002BE390` derives from `Class_002C3040`. It
defines slots 19, 21, 23 and 24 and has an implicit destructor.
The sound group `Class_002BE2D0` derives from `Class_002C2F80`. It has a
written destructor and empty slots 12 and 13. Slot 22 makes the manager.
Slot 3 updates group volumes before it calls the manager.
The three packet contexts each have a destructor and a buffer swap.
`Class_002BFD30` leaves the swap empty, `Class_002BFD10` alternates between
two halves of a buffer and `Class_002BFCF0` also counts the space reserved
outside the packet. Its destructor and swap both call the corresponding
method of `Class_002BFD10`, though its constructor leaves no store of that
class's vtable pointer.

The drawable servers share the base `Class_002BF880`, whose slot 3 tests
the view mask against both the server and its instances. Their groups share
`Class_002C2E68`, whose slots 23 and 24 run before and after the loop over
views. The type 28 group `Class_002BD1D8` makes the manager `Class_002C2998`.
Its table inherits 23 of 26 slots from `Class_002BF7A0`, whose own table
remains in assembly. The manager makes `renEEPrimContext`, whose table at
`0x002BD2A8` overrides slot 3 of `Class_002BF880` to link the visible
instances' parts into the render lists.

The factory brings in the groups for scripts (`Class_002BD910`), lights
(`Class_002BBBE8`), type 7 (`Class_002BBE68`), cameras (`Class_002BB968`)
and wads (`Class_002BFD50`). The script and wad groups also bring in their
bases `Class_002C2A78` and `Class_002C3B28`. All seven tables have 22 methods.
The wad group overrides slots 16 and 17 to push and pop a wad and its children.

The servers of types 10 (`Class_002BB348`) and 11 (`Class_002BD7C8`) share the base
`CountingServer`. Slots 4 to 6, 8 and 9 of both tables are still in assembly, and so
is slot 2 of the second.

The root server `Class_002C0898` shares slots 2, 3 and 23 to 26 with the type 16 server
(`Class_002BB268`) and slots 3 and 23 to 26 with `Class_002BFC10`. `RegisteredManager` is
our name for that common base. Its slots 2 and 3 are still in assembly.

The action map `Class_002BAFC0` supplies its table through the destructor in
slot 1. Slot 2 updates the axes and action masks.

The setting base `Class_002C0308` has 13 slots. Slots 12 and 13 are pure.
Seven number classes hold pointers to a float (`Class_002BACF0`), an
unsigned int (`Class_002BAD68`), an int (`Class_002BADE0`), a short
(`Class_002BAE58`), a signed char (`Class_002BAED0`), an unsigned char
(`Class_002BAF48`) or an unsigned short (`Class_002C0290`). The last is
also the base of `Class_002C01A0` (a half float) and `Class_002C0218`
(a fraction from 0 to 1). Both transfer a full float.

`Class_002C0128` tests and sets masked bits of a word. `Class_002C00B0`
transfers text or reads text to make a hash. For named values,
`Class_002BAC78` transfers a short and `Class_002BAC00` a signed char.
Both use type code 7. Their constructors take a table of names but keep
no copy of it.

The setting group `Class_002C03D0` has ten methods. It inherits slots 2 and 3
from `Class_002C0458`, whose table has only its destructor and these two.
The group for one instance (`Class_002BEAF8`) overrides the destructor and
slots 4 to 9. Its indices count the registry's shared settings first, then
the group's own entries. Its load callback calls slot 11, which is pure.
The callback entry `Class_002C0430` and the group for one type of instance
(`Class_002BEB60`) each override only the destructor. Both are implicit.
The normal build needs their constructors out of line to emit the tables
while the registry constructor is a near miss. The two unused copies are
[dropped](#dropped-functions).

The registry `Class_002BEA98` inherits the list of shared settings from
`Class_002BEBC0`. Both leave slot 2 pure and slot 3 empty. The registry
adds three pure slots to create, rebuild and delete an instance. Its
destructor deletes the tree nodes. Both virtuals of the instance base
`Class_002BEAD8` are inline. Its destructor returns saved data to the pool
and slot 2 is empty. The sample in `func_00182D68` brings in the table.

The file stream `Class_002C0380` implements both pure virtuals of
`Class_002C03A8`. One copies bytes and the other reads the next byte
without advancing. The destructor releases the shared buffer.
The scratchpad stream `Class_002BABD8` has the same base. Its three virtuals
are inline. The destructor subtracts the size of the value from the number
of bytes in use.

Once the source defines a class's first ordinary virtual, or refers to a
table whose virtuals are all inline, the object holds the table. `config/`
then places it:

1. Name the table in `config/symbol_addrs.txt`, `_vt$` and the mangled
   class name, with its size and no type: eight bytes for each method,
   the RTTI slot and the terminator. A secondary table adds `$` and the
   mangled name of the base it belongs to.
2. Name the function in every slot there too, inherited ones and those
   still in assembly included. A method that is not inline is declared in
   slot order and may stay undefined. An inline one must have its body and
   a `cpp` range at its address in the inline block.
3. Give the table a `.rodata` entry in the splat config and split again.
   The next table needs its own entry, `rodata` while it is assembly.

`tools/unit_pieces.py` refuses a table without a name or a range.
`tools/check_matches.py` compares its bytes and holds each `_vt$` name to the
class and address in `config/classes.toml`, because two classes can have
identical tables. It reads plain class names only. Extend `table_class` in
`tools/classes.py` when a table's class is a template or nested.

Until its first ordinary virtual is in source, a class's table stays in
assembly. Constructors and destructors can be matched before that: they
refer to the table by its name in `config/symbol_addrs.txt`.
