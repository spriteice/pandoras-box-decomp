# Compiler survey

**Game code (`0x100200` to `0x26B6D0` exclusive) was built with SN Systems ee-gcc
2.95.3 build 136, `-Os -G0 -fno-exceptions -fstrict-aliasing
-mvu0-use-vf0-vf31`.** The library region mixes compilers; [its rules](#the-library-region) are per module group.

## Evidence

`tools/compiler_id/run.py` compiles every case in `tools/compiler_id/cases/`
with every installed compiler and flag set and counts the instructions that
line up with the original. Each case is one function whose first line names
its address and size. GCC builds are assembled with their own assembler, and
fields covered by relocations are masked.

| Test function | Exercises | 2.95.3-136 `-Os` | Best other build |
|---|---|---|---|
| `wadContext::FindData` | loop, recursion, 6 saved registers | exact (65) | 49 |
| `stdDynaStringDB::GetDynaStringNode` | stack temporary, calls | exact (25) | 21 |
| `sys::Boot2` | call sequence | exact (28) | exact (2.9) |
| `vid::Flip` | wrapper | exact (7) | exact (2.9, 2.96) |
| `func_00172870` | int/float conversion | exact (17) | exact (2.95 builds) |
| `func_0017C418` | float stores | exact (9) | exact (all) |
| `func_0018E460` | float constants | exact (13) | exact (all) |
| `func_0021FCE8` | float compare and branch | exact (13) | exact (2.9, 2.95) |
| `func_00183150` | 59-case jump table | exact (15) | exact (2.9, 2.95) |
| `func_001D8730` | biased jump table | exact (21) | exact (2.9, 2.95) |
| `func_0016D148` | jump table, EE 3-operand `mult`, padded label | exact (22) | 17 |
| `ringBuffer::GetBytes` | buffer copy | exact (52) | 38 |

- **GCC 2.x for the EE.** `.rodata` holds 5,845 vtable entries in the GCC 2.x
  `{s16 delta, s16 index, void *pfn}` layout, which GCC 3.x (Itanium ABI) does
  not emit. ELF flags `0x20924001` and 8-byte function alignment fit ee-gcc.
- **SN 2.95, at `-Os`.** Float and switch code comes out the same from every
  SN 2.95 build (2.95.2-273a, 2.95.2-274, 2.95.3-107, 2.95.3-114 and
  2.95.3-136), so those cases confirm SN ee-gcc 2.95 at `-Os` but not the build.
- **Build 136 specifically.** It saves callee-saved registers with `sq` and
  lays out the frame the way the game does (`$ra` saved with `sd` at the
  bottom of the frame, `$s` registers with `sq` above it, `$s0` highest).
  3,672 of the game's 4,052 functions that save `$ra` share that layout. This
  is what separates 136 on `FindData` and `GetDynaStringNode`.
- **`-Os`, not `-O2`.** At `-O2` the loop in `FindData` is strength-reduced
  into a walking pointer; the game keeps the indexed form.
- **`-fno-exceptions`.** The only unwind frame in the executable, at
  `0x2A39B8`, describes 24 library functions (`0x285480`-`0x2863EC`). The
  game's one translation unit has none, and exceptions would give it one.
- **`-fstrict-aliasing`.** This version leaves the option off by default. With
  it, the scheduler may move a store past a load of an unrelated type. The
  cases above come out the same either way. These functions tell the two
  apart:
  - `func_0013DB98` and `func_00131570` match with the option and unchanged
    source. Without it, one store in each stays on the wrong side of the
    register saves or restores.
  - The constructor of `ServerContext` matches only with it.
  - `func_0013F970` and `func_0013FA20` match with it when `D_00331034` holds
    the address as an integer. As a pointer it matched only without the option.
  - Against it: the near miss `func_0013D710` differs in 50 of 100 words with
    the option and in 28 without. Its source was shaped without the option.
- **`-mvu0-use-vf0-vf31`.** The option lets the compiler allocate VU0's
  vector registers. An `asm` operand with the constraint `"j"` is then any of
  them, and the compiler writes the `lqc2`, `sqc2` and `vmove` for 128-bit
  values itself. Without the option, `"j"` does not compile.
  - `func_0012FD28`, `func_0012FF70`, `func_00130140`, `func_00130310` and
    `func_00130370` match with it. Their VU0 stores are scheduled among the
    register restores and their matrices pass through the stack, as values
    the compiler handles. For `func_00130370`, the best source with fixed
    register names and no option still differed in 2 words.
  - Of the 669 game functions with VU0 code, four share a result register
    chosen by hand. The cosine (`func_00183948`) loads an unused pi and
    the sine (`func_00183A00`) an unused half pi. Both number the even
    powers by exponent. In a cosine trial with separate operations the
    compiler omitted pi, moved the coefficient load into the arithmetic
    and reused low registers. `func_00183AB8` uses high registers for the
    paired calculation. Its only caller, `func_00183B88`, matches with
    just the extraction of the two lanes in assembly. The compiler handles
    the call and the cosine store.
  - The end of the range is open. `func_00130140` needs at least `vf8`, and
    compiler-looking code reaches `vf13`. Ends of 13, 15 and 31 give the same
    code so far. `vf31` covers every register the game uses.
  - The functions matched before it compile to the same bytes with it.
- **`-G0`.** The code makes no `$gp`-relative accesses.
- **Not Metrowerks.** The five Metrowerks 3.0 builds that run without a
  license reach at most 51 of 177 instructions on the first five cases.
- **The [library region](libraries.md) starts at `0x26B6D0`**, the first
  EE function of 989snd. Its code saves `$s` registers with `sq` and ends
  where libmpeg's `mpeg.o` starts at `0x26F228`. The change to `sd` saves
  follows that library boundary. It gives no independent evidence of a
  compiler change. Saves return to `sq` at `0x2894F4` and to `sd` again
  at `0x2941E8`. The survey below explains both changes.

## The library region

`config/library_compilers.toml` gives a compiler and flags for each module
group of the library region, with the evidence. `tools/libid.py --check`
requires its groups to cover the region in order, each identified unit to
lie in one group that lists the unit's modules, and the status to fit the
candidates: `settled` is one compiler and one flag set; `tied` means several
reproduce every case alike, and any of them may build the group; `open`
means no candidate reproduces all of the group's cases yet, and its
compilers are only leads. A unit in a tied group uses the first compiler and
flag set listed. An open group is settled by more or better cases before its
units are matched: matching one with a guessed compiler would steer its
source. Choosing any compiler for a library unit needs a survey result in
the table.

The cases are `tools/compiler_id/cases/lib_*.c`, 17 functions in C, run
with every installed build at its default flag sets plus `-O2 -G0`,
`-O3 -G0` and `-O2 -G8`.

| Group | Range | Rule | Status |
|---|---|---|---|
| 989snd | `0x26B6D0`-`0x26F228` | SN 2.95.3-136 `-Os -G0` | settled |
| Sony libmpeg, libipu, libgraph | `0x26F228`-`0x279E50` | ee-gcc 2.9 (990721 or 991111 builds), `-O2`, `-O3` or `-Os`, `-G0` | tied |
| Sony I/O libraries (libdma to libcheck) | `0x279E50`-`0x283668` | not sampled; lead ee-gcc 2.9 | open |
| libgcc | `0x283668`-`0x287378` | no case reproduces; lead ee-gcc 2.9 | open |
| libm | `0x287378`-`0x2891F0` | lead ee-gcc 2.9-991111-01 or -a, `-O2` or `-O3`, `-G0` (one case of three) | open |
| SN C library | `0x2891F0`-`0x293800` | SN 2.95.3-136 `-O2` or `-O3`, `-G0` | tied |
| Sony kernel (libkernl) | `0x293800`-`0x29ADE0` | no case separates; lead ee-gcc 2.9 | open |
| libgcc (64-bit helpers) | `0x29ADE0`-`0x29BB78` | not sampled | open |
| libsn | `0x29BB78`-`0x29BBA4` | ee-gcc 2.9, `-O2`, `-O3` or `-Os`, `-G0` (8 instructions) | tied |

- **989snd is game-style code.** All three cases match the game compiler at
  `-Os`; the two that save registers with `sq` separate build 136 from the
  other SN builds (64 of 73), ee-gcc 2.9 (58), 2.96 (12) and Metrowerks (11).
- **The Sony libraries were built with ee-gcc 2.9.** The libmpeg and
  libgraph cases save registers with `sd`, as the 2.9 builds do; all four
  2.9 builds reproduce them exactly, no SN 2.95 or Metrowerks build does,
  and 2.96 reaches at most 8 of 15. The four 2.9 builds and the three
  optimisation levels give the same code for these cases.
- **The C library is SN's, built with build 136 at `-O2` or `-O3`.** All
  three cases match; the lock function, which saves with `sq`, separates
  136 from the other SN builds and from 2.9, and `-Os` loses two cases.
  This is the `sq` run from `0x2894F4`; libkernl brings back `sd`.
- **libgcc stays open.** The best build, ee-gcc 2.9, reaches 24 of 89
  instructions, so the case sources are still wrong; the objects are
  byte-identical across the 2.9-era packages, which points to ee-gcc 2.9.
- **libm points to ee-gcc 2.9-991111-01 or -a.** `logf` matches exactly on
  those two builds at `-O2` and `-O3` and nowhere else (the other 2.9
  builds reach 18 of 82, the SN builds 48); it is the only case that
  separates them from the other 2.9 builds. `sin` reaches 49 of 61 and
  `fabs` nothing, so the group stays open until their sources are right.
- **libsn** is two tail-call wrappers. The 2.9 builds reproduce them with
  their padding; Metrowerks 3.0b22-020716 and -020926 reproduce the code
  but not the padding. Too few instructions to settle.
- **`-G0` everywhere.** No library function makes a `$gp`-relative access,
  and `-G8` adds such accesses to five cases on build 136.

## Branch-target alignment

The original pads 3,655 branch targets in the compiled game code to 8 bytes
with one `nop`. **The game's own compiler does this**: build 136 at
`-Os -G0 -fno-exceptions` emits `.p2align 3` before the first code label that
follows each loop-begin note, and its assembler fills the gap with a `nop`.
No toolchain change is needed; a padded label is a fact about the source.

- **The rule.** `shorten_branches` in GCC 2.95's `final.c` gives the first
  `CODE_LABEL` after every `NOTE_INSN_LOOP_BEG` the alignment `LOOP_ALIGN`,
  which SN's build sets to 3 (8 bytes), with no maximum skip. Labels after
  an unconditional jump get `LABEL_ALIGN_AFTER_BARRIER`, which is 2 (no
  padding) unless `-malign-jumps=3` is given; the game does not use it.
  Every SN 2.95 build here (2.95.2-273a, 2.95.2-274, 2.95.3-107, -114, -136)
  does the same at `-Os` and `-O2`. The 2.96 build aligns loops only at
  `-O2`, and the 2.9-ee-991111 build at both.
- **Every loop statement counts**, not only loops that run: `for`, `while`
  and `do`, including `while (0) {}` and an empty `do {} while (0)`, which is
  what a debug macro compiled out of a release build leaves. The note is
  placed before the statement, so the label aligned is the first one after
  it in the code: the loop's head for an ordinary loop, but for an empty
  loop whichever label comes next, often the end of an `if` or a `switch`.
  This is why padded labels are not only loop heads: of the padded labels,
  1,493 are loop heads, 2,066 forward branch targets and 96 jump-table
  targets, in 1,716 functions.
- **A loop head without padding** (about 150 of them) most likely means another
  label came between the loop note and the head, or the loop was written
  with `goto`; none has been matched yet to show which. A loop in inline
  assembly has no padding either (`BusyWait` in `include/game/frame.h`).
- **Proof.** With `default: do {} while (0); break;` added, `func_0016D148`
  matches byte for byte, padding included; without it, the compiler emits no
  padding there and stops at 17 of 22. A test file with a `for` loop, a
  `while` loop, a `do {} while (0)` and a plain `if` gets `.p2align 3` before
  exactly the three loop labels from every SN 2.95 build.
- **A loop statement also stops the scheduler.** Instructions do not move
  across a loop note, so an empty `do {} while (0)` at the start of a
  function keeps the register saves and argument copies ahead of the body.
  In a probe that stores a constant first, build 136 mixes the constant into
  the saves, and with the empty statement it finishes the saves first. This
  is weaker evidence than padding, because other source shapes can give the
  same order. Try the function without the statement first, and say in the
  comment above it that only the order shows it.
- **The earlier finding was wrong.** This page used to say no ee-gcc build
  pads branch targets. The cases it was based on either had no loop note
  before a misaligned label or were already aligned.

`tools/branch_align.py` measures the padding over the game region of the
split assembly (the range is in `config/regions.toml`), and lists the padded
labels of one function, which is where its source has a loop statement:

```bat
wsl -d gow-decomp -- sh tools/limit.sh python3 tools/branch_align.py
wsl -d gow-decomp -- sh tools/limit.sh python3 tools/branch_align.py --function func_0016D148
```

It also sorts every `nop` outside a delay slot, so that another source of
padding would show. Over the game region (5,932 functions; 6 handwritten,
skipped) the classes are:

| Class | Nops | What they are |
|---|---|---|
| pad | 3,655 | label padding, the rule above |
| loop | 1,314 | R5900 short-loop fix before a backward branch |
| hazard | 1,736 | assembler fill after a coprocessor move or compare whose result the next instruction reads |
| tail | 2,827 | function-end alignment |
| bare | 439 | shaped like padding, but no branch in the function reaches the next instruction |
| other | 19 | none of these |

The `bare` nops are almost all in runs of `instruction, nop` pairs at the
start of functions that nothing calls, most of them between `0x238B30` and
`0x244E00`: [the ends of unused functions](units.md#leftovers-of-unused-functions). The `other` nops do not end
at an 8-byte boundary, so none of them can be label padding; they are
explicit nops in hardware wait loops, before `mtsab`, and inside the runs
above. One follows the copy of a version string that nothing reads, in
`func_001898C0` (`src/game/moviePlayer.cpp`).

## Vtables and RTTI

Classes with virtual functions need one more flag than the functions
surveyed above. Build 136 with `-Os -G0 -fno-exceptions` puts each class's
type-info function (`__tf<class>`) in slot 0 of its vtable and emits that
function and the `__ti<class>` object. With `-fno-rtti` slot 0 is null,
neither is emitted, and the probe's own functions keep their size. Every
one of the game's 545 vtables has a null slot 0, so none points at a
type-info function: the game was built with RTTI off, and the game flags
include `-fno-rtti` ([units.md](units.md#vtables)). Functions without
virtual calls on classes cannot tell the two apart, so none of the
functions matched so far does. The vtable layout
itself is in [classes.md](classes.md#layout).

## Source shapes found so far

- The quaternion at `0x00183F60` matches as a constructor taking three
  vectors by value. Returning a plain 16-byte class in a trial passed
  the result in a register. Scaling at the end of each case lets the
  compiler share the first three scales and keep the fourth separate.
  In `func_00184210`, `Quaternion` with an empty default constructor and
  plain `Vector` give identical code. Both return the result in a register.
- Six chained float stores keep `0.0` in `$f0`; separate assignments become
  integer `sw $0`.
- A hash call must be its own statement before the lookup, or the argument of an
  inline function that holds the lookup (`stdDynaStringDB::Find` in
  `include/game/stdDynaStringDB.h`).
- A pointer test that sets a variable needs the null case first
  (`stdDynaStringDB::Find`). With two returns the found case can come first
  (`stdDynaStringDB::func_00175AB0`). There a conditional expression is eight
  bytes longer.
- `ringBuffer::GetBytes` needs an assert as its first statement. Only the
  instruction order shows it.
- Swapped registers can mean a missing result. `func_0013FA78` returns the
  count it stores. As a `void` function it has `$v0` and `$v1` swapped.
  Check whether a caller reads `$v0`.
- Build a matrix from inline helpers that return a vector or a matrix by value
  (`include/game/vector.h`). The compiler then makes the original's stack
  temporaries. A type with 128-bit members is copied with quadword loads and
  stores, one with plain floats with unaligned doublewords.
- A getter for a table entry begins with an assert (`ServerOf` and `ListIndex`
  in `include/game/serverContext.h`). Without it the index and the base swap
  registers in every caller.
- Pack floats into a vector with `FloatVector` in `include/game/vector.h`. SN's
  compiler replaces `%A0`, `%A1` and so on in `asm` text with 1 for the
  constraint alternative it chose and with 0 for the others, so the text can
  test them with `.if`. 222 functions hold 562 packs of four floats, each two
  `pcpyld` and a `ppacw`. In all 1,124 pairs, a zero beside another constant is
  an immediate load, which the text makes, and a zero beside a variable is a
  register move, which the compiler makes. `func_00243EC0` and `func_002429D0`
  also match in trials with this helper.
- In `func_001853D8`, directly constructed `FloatVector` rows go back to the
  stack after scaling. Assigning temporaries instead removes all three stores.
- Take a component of a packed vector with `GetX`, `GetY` or `GetZ` in the same
  header. The shuffle and the instruction after it are never apart in the 418
  cases, and that instruction moves the value to the FPU (363), to a general
  register (26) or to memory (29). So one `asm` has the three as alternatives.
  `func_001A0D10` and `func_001F5078` also match in trials with `GetX`. The
  fourth component goes through a `vaddw` to the x component first (`GetW`).
- A value computed in VU0 and used once can come out through another general
  register than expected. The compiler then gave the value itself a general
  register, because the getter that reads it takes only those. Slot 3 of `Class_002BE1F0`
  (`src/game/soundEmitter.cpp`) differed in 2 of 490 words until `GetX` got an
  alternative for a value in VU0. `func_0013CFF0` takes it, and shows what it is.
  The value goes to a general register, and `GetY` and `GetZ` first move their
  component to x in VU0. Only the general register has this alternative. The same
  function reads components of a VU0 value into the FPU with the shuffles.
- Two VU0 values in different registers, where the compiler puts the second in the
  register of the first, can mean an `asm` with a VU0 scratch register that its text
  does not use at that place. `func_0013CFF0` needs one in `GetY` and `GetZ`.
- A `switch` whose code tests for 0 before the range of its other cases can have
  a `case 0` written beside `default`. Slot 3 of `Class_002BE1F0` does not match
  without it.
- A constructor call whose result is ignored, with the pointer kept in a saved
  register, is a base or member constructor inside a written one. `new` alone
  uses the result. `func_00131460` needs this for `ServerNodeList` in
  `include/game/serverContext.h`.
- A call of an empty constructor for a plain local struct shows an implicit
  constructor, needed by a member whose empty one is written. It stays out of
  line, and a written one in the struct is inlined (`HullShapeHit` in
  `include/game/ballHull.h`).
- A getter for a linked node's successor also begins with an assert
  (`ContextMapNode::Next` in `include/game/contextPool.h`). Inlined into a
  constructor behind a null test, it keeps the two paths apart and stores the
  result through a copy of the stack address.
- A search whose entry and result share one register, cleared before each end test,
  has one variable that it sets back to 0 after a skipped entry
  (`FirstChainedEntry` in `src/game/flipPackets.cpp`). Returning the entry or 0
  from inside the loop gives two registers and a copy.
- The compiler folds a plain constant pointer into the code. When the original
  loads one from `.rodata`, it belongs to a constant struct or array
  (`D_002B14E0` in `src/game/script.cpp`).
- Storing a word field straight into a halfword narrows the load to `lhu`. An
  `lw` before the `sh` means the value went through a variable.
- One pointer in two saved registers can come from the shape of the returns.
  `func_00131C18` keeps its result and a copy of it apart only with a single
  return after an `if`/`else if`/`else` that sets the result on each path. With
  an early return the copy disappears, and a loop counter moves from the stack
  to a register.
- With `-fstrict-aliasing` the order of a store and a later load can show a
  field's type. In the last loop of `func_00134C20` the event's word at 0x10 is
  stored before the next context is loaded from an array of pointers. Of the
  types tried, that matches only with a `ServerContext *` for the word too.
- A stack copy that nothing reads can be the output of an inline getter. The
  compiler removes the copy unless an assert comes first in the getter
  (`SoundListener::GetPosition` in `include/game/soundEmitter.h`).
- A limited step added to a global can need a helper that takes the global by
  reference and reads it between the two limits (`SlewPitch` in
  `src/game/soundEmitter.cpp`).
- An empty loop that counts down is an array of objects with an empty
  constructor (`FileBasis` in `include/game/instanceHeader.h`).
- A walk over the tree of instances below a context is `ServerTreeIterator` in
  `include/game/serverContext.h`. Its signs are an empty loop that counts down
  from 15, an unaligned 8-byte copy from a stack temporary nothing writes, and
  a top index 0x80 bytes into the iterator. About 26 functions have it. A walk
  over items that hold the links themselves is `ItemTreeIterator` in
  `include/game/serverItem4.h`. The copy that never descends, as in
  `func_00132088`, is the same full iterator with a flag the compiler knows.
- A test the original first builds as 0 or 1 and then compares can come from
  the return type of an inline method. `ServerNodeStack::Empty` must return
  `int`. In other places a helper that returns the condition is itself wrong:
  `func_00132530` and `func_00132688` need `free > 0 || total < limit` written
  out. A local `int` that holds the comparison gives the same test
  (`func_001383A8`).
- A conditional move to null in the wrong direction or place can come from a
  missing assert at the start. `func_00131288` differs in 24 words without it.
- Swapped operands in an addition can mean a getter that returns a reference.
  In the constructor of `ServerItem4`, `ScriptData::Offset` in
  `include/game/serverItem4.h` must return the table entry by reference. By
  value, or indexed directly, the offset and the base trade places.
- A field read again on every pass of a search shows whose method the search
  is. `AttachmentNodeBase::PartData` in `src/game/serverItem4.cpp` reads
  through its `header` each time. As a method of the header, the compiler
  keeps the part's count in a register.
- The bodies of a `switch` keep their source order, and equal ones share only
  their ends. The constructor of `ServerItem4` needs three equal bodies in the
  order 5, 3, 4. One body for two of the cases is 30 instructions short.
- A null test before a link becomes an item, with the item 8 bytes lower, is a
  `static_cast` from a second base (`ServerItemLink` in
  `include/game/serverContext.h`).
- A destructor that never tests its flag belongs to a class with an empty
  `operator delete`, as in `ServerContext` and `ServerItem4`.
- A destructor that stores its class's table was written out. An implicit one
  stores only the table of the nearest base with a written one, which it
  inlines. Called from a written destructor, an implicit one stays out of line
  and gets the caller's flag. So two identical destructors for one table show a
  class without a table of its own (`ItemServer` in
  `include/game/serverItem4.h`).
- An accessor called out of line although it only returns its argument can be
  a method defined after its caller in the class body
  (`Class_002C0978::Record` in `include/game/serverContext.h`).
- The compiler writes out an inline constructor that nothing calls when the
  unit defines the class's first ordinary virtual. The game has no intact copy
  of such a constructor for `Class_002BDAB0`. Probably the original's linker
  dropped it, and so does [our build](units.md#dropped-functions).
- A table store missing from a chain of inlined constructors need not mean a
  missing class. The compiler drops a store that the next constructor repeats
  with no call in between (`ItemServer` in `include/game/serverItem4.h`).
- A 32-bit flag can be a `bool`, which has 4 bytes in this compiler. The
  compiler can move a `bool` store past an `int` access, probably because the
  types differ, so an `int` flag can leave the code in another order.
  `ItemServer::Slot12` differs in 42 words with an `int` in
  `TreeIteratorBase::skipChildren`.
- An index into a table that the code scales at run time, although it is a
  constant, can be the argument of a recursive inline function
  (`wadContext::PoolList` in `include/game/wadContext.h`). None of the loops
  tried gives the original's code.
- A load that ends up after a store it does not depend on can
  show an assert at the start of the method that uses the loaded pointer
  (`ItemServerRecord::ClearServer` in `include/game/serverManager.h`). The
  statement after the assert is a barrier for the scheduler, and it changes the
  order of the instructions well before it.
- A null result set only after a call, on its own path, can come from an
  inline function that returns `found ? found->Server() : 0`
  (`FindServer` in `src/game/serverManager.cpp`). With the plain field in place
  of the getter, the compiler sets the null before the call.
- An iterator that sets its link from its own accessors stores it through a
  pointer to the iterator and reads it straight from the stack. The end
  pointer's type also matters: `ServerItemListIterator` in
  `include/game/serverContext.h` needs the list head's own type, while other
  walks match with a plain link (`ServerNodeIterator`).
- An argument read before a call that the constructor also makes can show which
  of the two was a default argument. In `Class_002BF448`
  (`include/game/contextServer.h`), one constructor matches only with the current
  heap as a default argument, the other only with the heap asked for in its
  initialiser.
- A sum whose parts are added in an unexpected order can mean that one part was
  computed on its own first (`offsetC` in `AttachmentSource`,
  `include/game/serverContext.h`). Parentheses do not give the same code.
- An override that holds the whole code of the slot it overrides calls that slot
  by name, and the compiler inlines it. `Class_002C0620::Slot24` ends with
  `InstanceServer::Slot24`, whose own copy at `0x241030` a trial also matches
  with the same source.
- Two classes with the same code at separate addresses were probably one
  template, so their source has one text. A copy can hide what the other shows.
  Only `Class_002C0540::Slot23` needs the first assert and
  `ServerItemListIterator` in the inlined slot 23 of its base, and
  `ItemServerManager::Slot23` matches with both as well. An assert missing
  after a call may be the first statement of the function inlined there.
- A third caller can show that an assert belongs to the callers and not to the
  helper they share. The slots 22 of both managers match with one at the start
  of `Class_002C07E0::TakeIndex` or just before the call of `Add`. In
  `Class_002C3120::Slot2`, which calls the same helper, only the second works.
- A constant loaded again after a call was not an argument of the inlined
  function that makes the call. `ServerIndexStack` in
  `include/game/serverContext.h` needs a constructor of its own for the stack
  that always has 16 entries.
- A size computed before the call that gives the heap, although it is a later
  argument of the allocation, was the argument of an inline function
  (`AllocateAligned` in `include/game/heap.h`). Written out in place, the call
  for the heap comes first.
- Three identical inline functions that only return their argument's quadword,
  each followed by a different shuffle, are getters for the components of a
  vector. They are defined after `SetRotationRows` in `include/game/vector.h`,
  which calls them, and so stay out of line. `func_0010C310`, `func_0010D950`
  and `func_00111010` call them the same way.
- Stores of a matrix's temporaries that come once, after a loop, although each
  pass computes them, show rows returned as vectors and passed by value to the
  matrix constructor (`MultiplyVector` in `include/game/vector.h`). With the
  rows written into a local matrix, `func_00136BD8` stores them in every pass.
- A float moves to a VU0 register through `PackX` in the same header. The `asm`
  takes the float in a general register, so the compiler makes the move out of
  the FPU, and it has a scratch register like the getters. With both moves in
  the text, or with the scratch register left out, `func_00136870` differs.
- An unscaled copy of a row on the stack beside each scaled one can be a
  by-value argument passed on by reference to a function that begins with an
  assert (`ScaleRow` in the same header).
- Two passes over one list can share their loop variables.
  `Class_002C0620::Slot22` matches only if neither pass declares its own.
- A pointer loaded only after an inlined constructor's loop came in by
  reference to the object that holds it. `ServerTreeIterator` takes the
  `InstanceTree` in slots 3, 12 and 13 of the context server, not its root.
- Two objects of one type in separate places of a frame, on paths that exclude
  each other, can mean that one belongs to an inline function. With both
  requests written out in `Class_002BD8E0::Open` (`src/game/file.cpp`), the
  function is 24 bytes short.
- How a pointer becomes a 64-bit argument shows its cast. A direct cast to
  `long` adds no instruction. One through `unsigned int` clears the upper half
  (`Read` and `Open` in `src/game/file.cpp`).
- A copy with a run-time test of both addresses for 8-byte alignment and two
  loops of 32 bytes a pass can come from assigning a struct of `char` data
  (`MovieBlock` in `include/game/movie.h`) or from a fixed-size `memcpy`.
  Both match the 0x800-byte copy in `Class_002C0380::Refill`. The compiler
  writes both loops, so their heads have no padding.
- One getter with an assert can explain padded labels in several places:
  `MovieReader::At` in `include/game/movie.h` gives one in the poll and one
  after the block is taken. With the asserts written out in place of the
  getter, `func_00188848` does not match.
- One order in the source can give two orders of stores. `MovieReader::Open` and
  `MovieReader::Close` both reset the counts and then set the state. A state of
  0 is stored first in one, and a state of 2 second in the other.
- Two loops that share one early `return`, placed after the first of them, can
  each test their condition twice. In the two read loops of `func_0018AC20`
  (`src/game/moviePlayer.cpp`) the count is tested by `while (!left)` and again
  in the body. With `while (1)` and only the test in the body, the first loop
  ends in its own `return` and its head has no padding.
- One pointer in two registers can come from an assert between two reads of the
  global that holds it (the end of `func_0018AC20`). Read once into a local or a
  parameter, it stays in one register.
- Loads and stores of an address in an unexpected order can show that a field
  holds it as an integer. With `-fstrict-aliasing` the compiler may move a
  pointer load past an integer store, but not another integer's. With pointers
  for the frame or packet addresses in `MoviePlayer` (`include/game/movie.h`),
  `func_00189BD0` differs in 18 or 31 words.
- An enum is its own type to `-fstrict-aliasing`, so a load that passes an
  integer store fits a field that is one (`audioType` in `MoviePlayer`,
  `include/game/movie.h`). `func_0018A8F8` reads it before it stores the packet's
  size. With an `int` field the load comes after the store.
- The type a hardware register is written with can show in the order of the
  address calculations before the write. In the raw path of `func_0018A170`, two
  neighbours swap if the DMA address registers are written as integers and not as
  pointers.
- A byte taken from a word with both the shift and `& 0xFF` left in the code can
  be one variable changed in place. In `func_0018A170`, `header = header >> 24 &
  0xFF` as a statement of its own keeps the word, then the masked byte, in one
  saved register and the shifted value in another. With a new `unsigned char` for
  the byte, the mask goes and the word is not kept.
- The order of a `switch`'s cases can show in one branch only. Of the forms tried
  for `MovieDecodedBits` (`src/game/moviePlayer.cpp`), only the one with
  the 16 bit formats first gives the branch-likely instruction.
- A hardware register read twice through one address register can show an assert
  between the reads. Without the one in `func_0018A5E0`, the compiler forms the
  address again for the second read.
- Clearing one low bit of a global shows its sign. The compiler loads the mask of
  an `int` in one instruction and that of an `unsigned int` in two
  (`D_0032F1B4` in `include/game/frame.h`).
- A C library function under a placeholder name can cost a match, because the
  compiler knows the real one as a built-in function. As `func_00289294`, the
  copy in `func_0018A8F8` adds up its destination in another order. As `memcpy`
  it matches with the same source.
- An address formed again on one path of a loop can show an assert further along
  that path. In `func_0018AAA8` only an assert just before the `return` after a
  read error matches. At the start of the path it pads the same label.
- A value set first and replaced under an `if` is not the same as one set in both
  arms. With the first form for the work size in `func_00189BD0`, 55 words
  differ, a few of them far before it.
- `max.s` and `min.s` come from GNU C++'s `>?` and `<?` (`Clamp` in
  `include/game/math.h`). The compiler makes a compare and a branch
  from `a > b ? a : b`.
- Two stores of a vector to one stack slot that nothing reads can mean an inline
  function that takes it by reference and changes it in place (`Normalize` in
  `include/game/vector.h`).
- A constant that reaches VU0 without passing the FPU was an argument of the
  same helper that moves variables. `PackX` in the same header has an
  alternative for it, as `PackFloats` does.
- An inline `operator delete` can also have a copy out of line. The one of
  `Class_002BE810` is at `0x23CC18`. The derived destructor at `0x257DD8` calls
  it, and the other derived destructors have it inlined.
- A padded label needs a loop statement just before it in the source, and an
  unaligned one without padding usually has none (`PushHit` for `HullPair` below
  is an exception). Where no real loop fits, the original had
  an empty one, such as a compiled-out debug macro
  ([above](#branch-target-alignment)). This is the original's shape, not
  steering: the padding shows the loop note was there. Where only the
  instruction order shows one, the comment says so.
- A row product stored before the next row is loaded has an assert in the row
  helper, between the arithmetic and its result (`MultiplyRow` in
  `include/game/vector.h`). `func_00137508` needs it.
- A matrix stored and at once loaded again for a copy can mean a copying helper
  that takes references (`CopyMatrix` in `src/game/serverAttachment.cpp`). With
  a plain assignment the compiler stores the rows it still has in registers.
  Two addresses on the stack kept in registers, for members of one small
  struct, can likewise mean a helper that takes the members by reference
  (`ElementBitWalk` in `include/game/serverContext.h`).
- The loop pass turns an index into a moving pointer only if that saves enough
  for the length of the loop. An array still indexed from its start in the
  original can mean that its loop was longer at that point, for example through
  more layers of inline helpers (`func_00137AF8`, in [status](status.md#suggested-next-work)).
- An unused result register after a call can mean that the function returns that
  call's result (`func_001389D8` in `src/game/startup.cpp`). As a `void`
  function it keeps other values in other registers near its end.
- A check for a zero divisor where the divisor is a constant shows that the
  division is in an inline function that takes the divisor as an argument
  (`AllocateIopBuffer` in the same file).
- The address of a global formed before the call whose result goes into it can
  mean that the global is an object and an inline method makes the call
  (`NodePool` in `include/game/packet.h`). Written as an assignment, the call
  comes first.
- Two addresses at small distances from one symbol, one of them stored into, can
  be a small struct that ends there. `func_00138CB0` matches with the struct
  before the stack (`StackGuard` in `include/game/startup.h`) for both the heap's
  limit and the last store. With the address written as an integer sum, the
  compiler keeps it in a saved register across the calls.
- A field's type can also show only in the schedule of a run of copies. The
  constructor of `Class_002BDC50` (`include/game/ballHull.h`) needs a type
  other than an integer for the word at 0x38, where an `enum` fits its use. Its
  vector is copied through the 128-bit member. With an assignment of the whole
  struct, the same stores come in another order.
- An assert can show only in the delay slots. Several branches to one label, each
  with a copy of the label's first instructions in its delay slot, although the
  next instruction would fit there too, mean a loop note just before the label.
  The compiler then takes the branches for likely ones. In step 2 of
  `func_00189020` (`src/game/movie.cpp`) an assert as the last statement of the
  innermost `if` gives it. Without it the block is 4 instructions shorter.
- A padded `else` label can come from an assert at the end of the branch before it.
  In step 11 of the same function, the assert after the first store of the mode
  matches. At the start of the `else` branch it leaves the `else` label unpadded.
- A copy of a call's result that comes before the next call's constant arguments
  can show an assert between the two calls (step 2 of the same function).
- A member pointer read again after a store through it can mean an inline helper
  that takes the pointer member by reference (`TransformSphere` in
  `src/game/ballHull.cpp`). With the pointer passed by value,
  `func_0013AA68` does not match.
- An array index scaled again for each use of one element, in code that otherwise
  shares common subexpressions, can mean a small inline function for each use. The
  constructor of `SoundEmitterHeader` (`src/game/soundEmitter.cpp`) scales it three
  times only with that shape.
- When a block copy is followed by a word copied through its first register, the
  word can be the end of the copied struct. In the same constructor the settings
  are nine words. With eight and a separate word, at best four
  instructions differ, two of them the arguments of an earlier call.
- An append to a circular list can hold two asserts that only the order shows.
  `SoundEmitter::Play` (`include/game/soundEmitter.h`) needs one in the link's
  `InsertBefore` (`RenderLink` in `include/game/packet.h`), after it reads the old
  tail, and one at the start of the list's
  `PushBack`. Without the first 4 words differ, without the second 2.
- A member's address formed only after an argument is saved, in a method that
  passes the member to an inline helper, can show an assert as the method's first
  statement. In `Class_002BE110::Slot21` (`src/game/soundEmitter.cpp`) an
  assert at the start of either helper does not give that order.
- An address of a field formed before a loop, although only the loop reads the
  field, can be a reference bound before it (`SoundEmitter::HasSound` in
  `src/game/soundEmitter.cpp`).
- An iterator whose cursor should stay in a register but goes to the stack can
  need the items' own link type for the cursor. `SoundEmitter::func_00171008`
  differs in 16 words with the plain link of `ServerNodeIterator`
  (`PlayingSoundIterator` in `include/game/soundEmitter.h`).
- A constant operand of `>?` loaded before the other operand is computed can be an
  argument of an inline function. In `func_00170EA8` the limit written in place
  differs in 10 words, as an argument of `AtLeast` in 4.
- A cast from float to `int` converts into a second FPU register in every form
  tried. The game region has 260 such conversions and 142 within one FPU register,
  139 of which then move to a general register and none of which is stored from the
  FPU. In 72 of the 139 other instructions come between the two, so they were
  probably two statements of an inline assembly helper. No plain C++ found gives
  that code. `func_00170EA8` and `func_00142E00` match with such a helper (`ToInt`
  in `include/game/math.h`), which spriteice allowed on 2026-12-26 and 2026-12-27
  for these two only. Any other function that needs it needs a new approval.
- A store address formed only after the stored value's conversion can be a reference
  parameter of an inline function (`SetChannel` in `src/game/displayCopy.cpp`). A
  plain assignment forms it first.
- Two assembly instructions in one `asm` statement count as one instruction when
  the compiler ranks variables for registers, and as two in separate statements.
  A variable that is live across them then ranks lower. In
  `Class_002BDC50::Slot6` two variables tied and got each other's registers
  until `EqualWords` (`include/game/vector.h`) had one statement for each
  instruction. When only a register swap is left, compare the live ranges in the
  compiler's `-dl` and `-dg` dumps, and try the helpers in the longer range.
- Stack slots that nothing uses can come from code under a condition that is false
  when compiling. The compiler removes the code but keeps its slots. The sphere
  test of the ball hull has the two gaps that the segment test's case for flat
  parts would leave (`hasParts` in `Class_002BDC50::Slot6`). An ordinary variable
  set to false does not do it: a test of it stays in the second loop.
- A sum in a variable of its own, apart from the product it adds up, can get
  a VU0 register where a shared variable does not (`Dot4` in
  `include/game/vector.h`, for `Class_002BDC50::Slot5`).
- An `asm` input tied to an output by number (`"1"`) lets the compiler fold any
  expression into it, a conversion from `int` included. It then stops with an
  impossible reload. `func_0013A570` converts three bytes and packs them, so the
  `PackFloats` with three components in `include/game/vector.h` has no tied
  operands. The one with four needs them. Without them `func_00130D28` and the
  constructor of `Class_002BDC50` do not match. No single set of constraints
  tried serves both.
- One constant put in a register for each of two `asm` statements, where the compiler
  uses one register for both, can mean an early-clobbered scratch register (`"=&r"`) in the first.
  Two of the three cases of `func_0013CFF0` pack a zero in each pair, and need it in
  the first pair of the same three-component `PackFloats`. `func_0013A570` matches either way.
- Inline functions that return a `bool` made with `&&` leave a 0 or 1 in a register
  that is tested again (`IsLargestZ` in `src/game/ballHull.cpp`). A plain `if` with
  the same tests branches directly. One that returns a single float comparison leaves
  it too (`IsContactOutside` in the same file).
- A list walk entered by a jump to its step, with the step and the end test at the
  bottom, can be a `while` over an inline function that steps and returns `false` at the
  end from an `if` (`NextRenderLink` in `src/game/packet.cpp`). With both in the
  loop, or in one function that returns the comparison, the step and the test come
  first. Two functions, one for each, also match.
- A vector loaded once before a loop and kept in one register for its passes and for the
  code after it can be a copy of a copy. In `func_0013CA50` the loop reads `tested`, a copy
  of `centre`, itself a copy of `start`. The compiler replaces a copy across blocks by
  its source, but here only one step back. With `start` in the loop, each pass loads
  it from the stack. With `centre`, two registers are loaded before the loop.
- A value that stays in VU0 between an inline function's arithmetic and the caller's can
  show a packed form of that function (`PackedDot4`, of which `Dot4` is the
  float, in `include/game/vector.h`).
- The w component always passes through the FPU, even when it is only stored
  (`GetW` in the same header, for `Class_002BDC50::Slot10`). `GetX` has an
  alternative that stores straight from a general register.
- An address formed early for the store of a cleared vector can be an inline
  function that takes the vector by reference (`ClearVector` in
  `src/game/ballHull.cpp`). Written out in `Class_002BDC50::Slot8`, the same
  store does not match.
- One value in two saved registers can be two variables that hold it.
  `Class_002BDC50::Slot8` keeps the first element of a part once for the step to
  the next part and once for the depth call, and matches only with both.
- A choice between two variables can need a third that is set on both sides.
  The three heaps in `src/game/ballHull.cpp` differ here: slots 5 and 6 and
  `func_0013B7E8` match with the next child updated in place, and `func_0013B048`
  only with one assigned in each case.
- An address computed twice, for a loop's test and again in its body, can mean
  an assert at the start of the body (`PushHit` for `HullShapeHit` in the same
  file). An unaligned label after the loop does not speak against it. In
  `func_0013B7E8` none of the labels after the three copies of its push loop is
  padded, and it matches only with the assert. The reason is not known.
- One calculation that appears twice with the same inputs, but shares its first part, can
  be two calls of one inline function. In `func_0013B7E8` the two distances to a plane
  (`BallPlaneDistance`) share the product and the offset, which stay in registers. The
  sums are repeated, probably because each step overwrites the last one. The source
  probably measured the start and the end of a movement, which is zero here.
- A struct on the stack that is filled inside a loop, where the compiler would keep its
  fields in registers and store them after the loop, can show an assert before the
  stores. `SetCrossing` in the same file needs it in an inline function of its own,
  after a value is computed from the arguments. In the caller it does not match.
- The step of an index after its use can be a statement of its own.
  In `func_0013B7E8`, `[element++]` in the subscript adds register moves.
- A float constant that code loads from `.rodata` can be a plain literal. Build
  136 writes most floats as immediates, but puts very large ones (1.0e38 is one,
  9.0e37 is not) and denormals there, one copy for each function. The lowest float
  is at `0x2B16A0` and again at `0x2B16A4`, for `func_0013B648` and
  `func_0013B7E8`.
- A field read that waits for the stores before it can show a reference for those
  stores. Without one, the second half of `func_0013C6A0` in the same file reads
  the item and its owner earlier. The first half matches either way.
- A value made before a struct copy and used only after it needs a statement of its
  own before the copy, as the zero vector in the second half of `func_0013C3C0`.
  Made after the copy, 26 words differ.
- A constant in a saved register from the start of a function, although only code far
  below uses it, can be a named local. `func_0013C050` in the same file keeps 1.0 that way.
  With a literal at each use, in the caller or in the helper, it does not match.
- Whether steps are one expression or separate statements can show in the code. In
  `func_0013E1F8` (`src/game/heap.cpp`) the size is masked in one statement and
  reduced by 2 in the next. In the constructor of `PerformanceCounter` the control
  word is built in three. As one expression, neither matches.
- A check for a zero divisor can also stay at some divisions by a constant without an inline
  function. The seeding in `src/game/random.cpp` matches with plain expressions.
- A struct copy whose last word is unaligned too, although the struct holds only floats
  and words, can be a packed member (`CameraParams` in `include/game/camera.h`). It is 8
  bytes longer than the plain copy.
- A constant and a parameter that share one saved register can show an assert as a
  constructor's first statement. Without it in the constructor of `Camera`
  (`src/game/camera.cpp`) the constant gets a register of its own.
- A loop that copies array elements and moves only the source pointer can come from an
  ordinary index. `CameraHeader`'s file constructor in the same file reads the destination
  array from a field again in every pass, so only the source becomes a pointer.
- An empty string with a one-byte size in `config/symbol_addrs.txt` leaves its padding
  without a label, and the class and reference maps refuse the split. `D_002B1300` has no
  size for that reason.
- A byte kept across a call and tested only afterwards can be a saved index.
  In `PrimInstance::func_00141030`, saving the opposite index instead moves
  the test into the call's delay slot.
- A store that waits for a division can hold back only the stores after it in the source.
  `PrimInstance::func_001413E8` (`src/game/primInstance.cpp`) matches with the count's
  remainder stored before the whole tag is written. Stored where the original's
  instruction stands, between the tag's words, the last word is cleared too early.
- One assert at entry can both keep the register saves ahead of the first
  store and pad a later branch target. In `PrimInstance::func_001417D8` it
  aligns the target after the call to `func_001413E8` even without a second
  assert inside the branch.
- In `DrawView::FirstCamera` (`include/game/primInstance.h`), an inline
  getter for the list item keeps the null return on the empty branch.
  A direct field read clears the camera pointer before the list test.
- A vertex stored before the tag in front of it can show that the tag's words have
  their own type. `func_001421E0` matches with all four words as an enum
  (`GifTagWord` in `include/game/packet.h`). With any of them a plain integer it
  does not match.
- A comparison used as an integer argument can come from an explicit
  `condition ? 0 : 1`. With `!condition` in case 2 of `func_00143008`,
  the compiler sets the argument in a different branch delay slot.
- In `func_001431F8` the two rectangles share the variables for width and
  height in subpixels. With a separate pair for each rectangle, the saved
  registers change before the first DMA tag.
- In `func_00143C98` an `unsigned char` result returned as an `int` preserves
  the boolean byte. With a `bool` local the compiler reduces it to 0 or 1
  and reverses the operands of the comparison shared by strings and floats.
- In `func_00143620` the display page goes into a local before the call to
  `GsFrame`. Reading it in the argument changes registers as far back as
  the first GIF tag.
- In `CopyScriptData` (`src/game/scriptValue.cpp`), an indexed word copy with
  `i <= last` counts down and steps both pointers when `last` holds
  `(size - 1) >> 2`. Writing the shift in the test leaves the loop counting up.
- The compiler can move part of a loop ahead of the loop itself. In
  `func_00144680` the code that unlinks through the previous handler lands
  before the removal loop, and an assert at entry or at the start of the
  insertion branch pads its label.
- A constant that a function stores in `.bss` on its first call, behind a
  guard word, is a local static set from the `strlen` of a literal. The
  compiler puts in the number only after it has made the static one that
  needs code. `func_00144A20` and `func_00144BE8` match this way.
- In `func_00144F18`, build 136 puts the three explicitly zero-initialised
  local statics in `.data`. Without the initialisers they go in `.bss`.
- In `func_001452F8`, the switch's default label has its own address when
  `code = next` is the step of the `for` loop. Moving the assignment to the
  end of the body merges the two labels and swaps the registers for
  `clip` and `next`.
- The type and pointer passed by address to `ScriptStack::Pop` occupy
  consecutive four-byte slots. In `ACTION_SET_VARIABLE`, two local structs
  holding the same pairs start 16 bytes apart instead of eight.
- In all five unaligned reads in the interpreter, the compiler schedules a
  pointer calculation between the two halves of the load. Packed members,
  `memcpy` from the stream and `__builtin_getunaligned` keep the halves
  together, so `ReadUnalignedWord` uses a separate `asm` for each. spriteice
  allowed that on 2026-12-30 for this function only. In the rest of the game
  region 53 of 54 such reads are together. The other is in `func_0016F1D8`,
  which has four of the 53. Any other function that needs the helper needs a
  new approval.
- In `func_00173090` the iterator holds a bank pointer and compares its link
  with the head using `!=`. Negating an equality test at the call loses the
  likely branch at the end of the loop.
- The bank status getter takes the handle and starts with an assert. With
  the masked slot in a local, the mask comes before the status pointer load.
- An inline request takes the handle and the sound pointer. Written out in
  the loop, the handle load moves into the call's delay slot.
- Put the finish path in the `else` after the request and leave the loop
  with `break`. With an enum for the state, the original store order comes from
  clearing the data pointer, returning the bank to its server, and then setting
  the state and the counter.
- In `src/game/soundBank.cpp` only the order shows four asserts. Without one
  at entry, `func_00173718` copies the sound pointer before saving the return
  address. Without one in `func_00173848` or `func_00173890` the compiler
  starts setting up the driver call before it reads the flags.
  In `func_001738D8` the assert follows the cast.
  Without it the handle is stored first in either source order.
  `func_001737F8` matches with or without the assert in `QueueStop` when the
  source clears the handle before the state.
- `ItemHeader::IsType` as a condition compares with an exclusive or.
  `Type() == SOUND_KIND` loads the constant and compares directly, as in
  `func_00173570`.
- In slot 24 of the sound server (`src/game/soundBank.cpp`), an assert inside
  the wait makes the compiler form both global addresses on every pass.
  Without it, two saved registers hold them across the call. A second assert
  pads the label after the wait. Both tests also match in inline helpers.
  The assert in `QueueStop` pads the join after the driver call. Moving it
  after the call puts the first store in a likely branch's delay slot.
- Slot 25 tests a `bool` local. A helper takes the id by value, so the stack
  copy comes only after the loop bit passes. Testing the expression directly
  or passing the address of the field changes the code.
- Slot 19 tests the pool result before placement `new`. The pool overload
  of `operator new` used for emitters omits that test. Adding `throw()` to
  such an overload gives a test but changes how the result is returned.
- In slot 3 of the sound server the outer handle test encloses the stop.
  With the tests side by side the first branch goes to the second test.
  Passing the handle by value to `QueueStop` lets the call reuse the inner
  test's load. Passing the sound pointer adds another load. The assert
  in `QueueStop` pads the join here and in slot 24.
- The same function takes the louder channel through an inline function with
  `short` arguments and result. With `>?` or a plain `if` the loop differs.
  Its result must be a local before the test that uses it.
- At the start of a sound, slot 3 sets `waiting` from a global and then
  sets the handle to a constant. The compiler stores the handle first.
  The opposite source order also matches if a local holds the update
  number before both stores.
- Slot 3 builds the start request in place. Saving the id before copying
  the parameters gives the same code as an inline helper that takes the
  id by value. Reading it after the copy changes 36 words.
- `func_001746D8` compares the global with its argument. With the operands
  swapped only the branch differs. One assert at entry keeps the register
  saves ahead of the load and pads the label at the end.
- In slot 10 of the sound server a local holds the entry's name before the
  allocation. As a direct argument it is formed after the call.
- In slot 3 of the sound group the conversion of the volume to `int` is a
  statement of its own, before the scale. Written into the product, the
  scale is loaded before the volume is saved as sent.
- The same loop needs both empty cases, 0 and 2. With only case 2,
  23 words differ. With only case 0, the function is 16 bytes short.
  A local holds the fade step. With the literal in both active cases,
  each case loads it.
- The padded label after the group mask update shows an assert. It matches
  both before the driver call and between the call and the mask update.
- `Pad::Pressed` in `include/game/pad.h` needs an assert, as `Released`
  does. Without it slot 3 reads `previous` first and four words differ.
- The sound group adds the offset of pad 1 separately. An inline accessor
  (`PadAt` in the same header) and a local index both match. A literal
  subscript or a reference bound to that element changes 11 words.
- An index stored in a halfword can come from an unsigned byte distance
  divided by the size of one element. In `stdTreeNode::IndexOf`
  (`include/game/stdTree.h`), subtracting typed pointers gives a signed
  shift even with an unsigned result. That changes 24 words in the left
  rotation. Returning `unsigned short` adds a mask to each of the 15
  sentinel lookups.
- Neighbouring fields set to one value out of order can come from a chained
  assignment, which stores from right to left. The constructor of
  `stdTreeNode` clears its three links this way.
- A `while` can pad a forward target at the jump to its first test.
  In `func_001769F8` the compiler aligns that jump to eight bytes and the
  loop body to four. The loop alone explains the padding.
- The address of a global pointer kept in a register of its own for one later
  read can mean an inline accessor that returns the pointer by reference.
  `func_00176FC8` needs one in `stdTreeNode::SetParent` and one that returns by
  value in the tree's own functions (`include/game/stdTree.h`). No single
  accessor tried matches all of the tree. The original declarations are unknown.
- A null test and the field read behind it can need an inline helper with a getter
  inside: `CurrentWadListPool` in `src/game/listPool.cpp`. Reading the field
  directly or testing in the caller changes four words of `func_00178DF8`. The
  assert in `ServerOf` pads the join after the test.
- Two calls of an inline helper at the ends of separate branches can leave
  one copy of its code and still pad the second branch. In `func_001789E0`
  both branches call `AppendToCurrentRecord`. A single call after them
  loses the padding and tests the header for null again.
- A push onto a global stack can have two asserts. In slot 16 of
  `Class_002BFD50` (`src/game/serverFactory.cpp`), one in the helper keeps
  the argument load ahead of the stack address. One in the stack method
  keeps the index load ahead of the address of the separate copy.
- In `Vibration::Update` the two motors share one local for the phase step.
  Giving each motor its own local changes both phase calculations and
  shortens the function by eight bytes. An inline helper for the phase
  does not match either.
- In `Pad::Read` the assert in the outer switch's default changes two
  exits inside the inner switch. Without it the compiler starts reading the
  buffer on a failed read and starts setting up the motors even when the
  profile result is zero. The function is eight bytes shorter.
- Several loops in a row can share one counter. `Class_002BAFC0::Slot2`
  (`src/game/actionMap.cpp`) differs when each of its three binding loops
  declares its own.
- A test of one button can take the button's index and build the mask after its
  assert (`Pad::PressedIndex` in `include/game/pad.h`). With the mask built by
  the caller and passed to `Pad::Pressed`, the action map's update differs.
- In `PadStick::Update` both calls to `Pad::Value` come before either axis
  is smoothed. If X is smoothed before Y is read, the compiler omits a
  copy of X for the angle call and leaves the first fold without padding.
  The assert in `Value` already aligns that join. Another just before the
  fold changes four words.
- In `func_0017C860` a local pointer to "MAT_" keeps the call to `strcpy`.
  With the literal as the argument the compiler copies it inline.
  Only the order shows the assert after `strcat`. Without it the compiler
  prepares the destination first.
- The position of integer parameters among floats can change which
  registers hold them across calls. In the same function, putting both
  integers after eight, nine or ten floats gives the same code. With both
  before the floats the compiler swaps their saved registers.
- A caller can show the sign of a mask word that the callee only copies.
  In `func_0017D0A0` the high word of the keep mask for "trail1" is a
  signed -1. With an unsigned parameter the call takes one more instruction.
  Putting the five floats before the masks matches both calls and
  `func_0017CA38` itself. Putting them between the two masks also matches.
- The assert at the start of the float `Clamp` pads the fallback in
  `func_0017D778` and puts the upper limit first. An assert before the
  call also pads the fallback but changes the calculation. The call in
  `ServerAttachment::func_001383A8` matches with or without the assert.
- When copying four bytes into a local word, build 136 merges the first
  byte into the word and stores the other three separately. This needs
  the byte view of the word at each assignment (`ReadSettingBits` in
  `include/game/setting.h` and `func_0017D970` in `src/game/setting.cpp`).
  With a local pointer to the destination bytes it stores all four separately,
  and an inline helper for the copy alone changes the code too.
- A bit-field that is shifted down before the test for zero, then masked again
  when it is used, comes from a getter (`SettingFormat::Count` in
  `include/game/setting.h`). A direct read of the field tests it in place, and
  a getter that shifts and masks a plain word is masked only once.
- The 16-bit float conversions in `Class_002C01A0` use `FloatFromBits`
  to set the scale through an unsigned integer reference to a float.
  With a union for the scale the compiler orders both conversions differently.
- In `Class_002C00B0::Transfer`, the two inline helpers each take the
  destination and length. The hash helper reads into its own local array.
  Passing that array on to a common reader makes build 136 keep its address
  in an extra saved register. The text helper computes the byte count
  before calling the stream. With `strlen` in the argument list the compiler
  can start the virtual call lookup before it measures the string.
- In `src/game/wadLists.cpp` the two removal loops and the first loop of
  the destructor need the list head on the left of the comparison, as in
  `&lists->groups != node`.
- The constructor of `Class_002C0380` forms the buffer's address before the test
  of the in-use flag and stores it after. The address is the argument of an inline
  function that makes the test (`ClaimBuffer` in `src/game/Class_002C0380.cpp`).
  Written out in place, without a local for the address, it does not match.
- In `func_0017E7A0` one pointer scans the name and then holds the result
  of the lookup. With separate variables the compiler swaps the registers
  of the saved block and the directory.
- An `operator delete` with a body in its class, called out of line by the class's
  destructor, is defined after it (`Class_002C03D0` in `include/game/setting.h`).
  Defined before the destructor, it is inlined there.
- Eight stores to neighbouring globals that each form the whole address show separate
  variables (`func_0017F1C8` in `src/game/Class_002C03D0.cpp`). With one array the
  compiler keeps its address in a register and the function is 16 bytes shorter.
- In `func_0017FD10` the two passes over a group share one return for all
  four successful comparisons. Each hash comparison has its own index store
  and return in the source. With one block for each pass and a local for the
  wanted hash, the registers differ. An inline function for the comparison makes
  the function 8 bytes longer. The count is a `short`, as are the arguments of
  both bounds helpers. An `int` count adds a conversion at the upper bound.
- An assert just before a return can show only in the order of the restores.
  In `func_00180BC8` and `func_00180C50` the first two restores trade places
  without it. In the first function an assert before the call that restores
  the group leaves the same difference.
- Taking the address of an inline static method can leave an undefined
  reference. Build 136 did this for the load callback of `Class_002BEAF8`
  while its first ordinary virtual (slot 4) was in assembly. With slot 4
  in source it emits `OnSettingLoaded` between slot 8 and `operator delete`,
  as in the original. A free inline function also matches the callback's
  bytes. Its place in the inline block suggests a method.
- An accessor for one field can change the code of an inlined iterator. In `Slot7` of
  `Class_002BEAF8` the second walk reads the iterator from the stack again in each round
  only if its constructor and `Advance` call `RenderLink::Next()`. With `next` read
  directly in both, the function is 32 bytes shorter.
- A `float` constant read from a local aggregate, such as a structure with one
  member or an array of one, gives longer code than a plain or named constant. In
  `SetFloat` of `Class_002C0218` in `include/game/setting.h` only the aggregate matches.
- When the unit defines a class's first ordinary virtual only because the
  class's user is still a near miss, the inline constructor is written out too.
  It is a [dropped function](units.md#dropped-functions).
- In the recursive name search `func_00182A10`, return a successful left
  result before testing the right link. Testing both conditions together
  leaves the same size but changes the register choices in 20 words.
  Reusing the current instance for the result shortens the code by eight
  bytes.
- The empty wait for a change in the vblank count in `func_001830D8`
  matches with `do {} while (D_00334F58 == vblank);`. With a plain
  `while` loop, build 136 leaves the loop head unaligned and exchanges
  the registers for the address and the saved count.
- Updates of several globals that each finish before the next starts can show that
  all of them are volatile. The handler `func_00182F28` updates three, and with
  `D_0029C7D8` plain, build 136 overlaps the updates in all six statement orders.
- In `func_001832E8`, build 136 passes bit 1 of an `int` as a `short`.
  `(flags & 2) > 0` matches. With `!= 0` or a conditional that selects
  1 or 0, the same two instructions differ. An inline helper returning
  either `int` or `bool` matches with `> 0`.
- A local set from an inline function that returns a global can keep a copy
  that a direct read does not. In `func_00183360` the display width matches
  only that way, and only if the local is set before the first field that uses
  it. With the direct read there the function comes out shorter. With
  the direct read after that field, six instructions use the other copy.
- An empty delay slot where the branch target starts with a load can show that
  the load is volatile. In `func_00183360` every plain form tried moves that
  load into the slot.

## Running the survey

Give each case a unique name across `.c` and `.cpp` files in `tools/compiler_id/cases/`.
The extension selects C or C++, and the survey defaults to `-G0` unless a flag set supplies its own `-G` option.
Each GCC build's driver assembles with the build's own assembler; GNU `as` for
the R5900 refuses some of the 2.9 builds' output (`li.d`).

From the repository root, on at most four processors:

```bat
wsl -d gow-decomp -- env GOW_CPUS=0-3 sh tools/limit.sh python3 tools/compiler_id/run.py
wsl -d gow-decomp -- env GOW_CPUS=0-3 sh tools/limit.sh python3 tools/compiler_id/run.py --only "ee-gcc2.95.3-136" --flags=-Os
wsl -d gow-decomp -- sh tools/limit.sh python3 tools/compiler_id/run.py --diff ee-gcc2.95.3-136 sys_Boot2 --flags=-Os
```

The Metrowerks builds take about 5 seconds per compile under Wine; a full
survey of them takes hours.
