# Status

Where the project setup stands, the open blockers, and the work suggested
next. The plan itself is private; this page says what is pending in words.

## Progress

Functions and data that match the original byte for byte, from the
[match records](matching.md#match-records). Bytes include alignment padding.
A function counts toward the region that holds its start
(`config/regions.toml`). Near misses do not count as matched. After any
change to `src/`, the match records or the regions, rewrite the table in the
distro and commit it; CI fails while it is out of date.

```sh
sh tools/limit.sh python3 tools/check_matches.py --status write
```

<!-- progress: written by tools/check_matches.py --status write, never by hand -->

| `.text` region | Addresses | Functions matched | Near misses | Bytes matched | Share |
|---|---|---:|---:|---:|---:|
| `startup` | `0x00100000`-`0x00100200` | 0 / 4 | 0 | 0 / 512 | 0.00% |
| `game_code` | `0x00100200`-`0x0026b6d0` | 524 / 5,935 | 5 | 106,136 / 1,488,080 | 7.13% |
| `library` | `0x0026b6d0`-`0x0029bba4` | 0 / 900 | 0 | 0 / 197,844 | 0.00% |
| All of `.text` |  | 524 / 6,839 | 5 | 106,136 / 1,686,436 | 6.29% |

Functions marked `FAKEMATCH`: 0.

| Data section | Ranges matched | Bytes matched | Share |
|---|---:|---:|---:|
| `.data` | 0 / 1 | 0 / 87,808 | 0.00% |
| `.rodata` | 51 / 85 | 4,868 / 89,368 | 5.45% |

<!-- progress: end -->

## Setup steps

| Step | Status | What exists / what is missing |
|---|---|---|
| Repository | Done | Public on GitHub, default branch `main`, work on `claude/<topic>` branches |
| Rules | Done | [agents.md](agents.md), [contributing.md](contributing.md); `AGENTS.md` and `CLAUDE.md` point to them. No README file |
| Guard | Done | `tools/check_repo.py`, `config/guard.toml`, `config/disc_files.toml` (all 15 disc files), `.githooks/pre-push`, the `guard` CI job |
| Verify the disc, copy the executable | Done | `tools/extract_disc.py` checks the executable against `config/executables.toml`; `tools/hash_disc.py --check` checks the whole disc |
| [One-command PC setup](build.md#one-time-setup) | Offline tests in place | `tools/setup_pc.py` imports WSL 2, runs `tools/setup_distro.py` and sets up the Windows venv and guard hook. Fresh PC run pending |
| Pin every tool | In use | `config/toolchain.toml` covers Ubuntu, compilers, official wibo, Codex, objdiff-cli and Python. `config/requirements.txt` pins Python packages by hash. Selected apt packages have version prefixes |
| Split and relink | Done | splat and GNU ld; the executable relinks to its SHA-1 |
| [Unit data](units.md#splat-segments) | Done | The game compiles as one unit. The matched functions, six switch tables and 31 [vtables](units.md#linking-a-vtable-from-source) link from its pieces |
| [Reference map](refmap.md) | Done | `tools/refmap.py` maps the split and checks call and reference targets against compiled objects |
| [Classes](classes.md) | In use | `tools/classes.py` recovers installers, base chains and allocation sizes and checks `config/classes.toml` |
| [Batch picker](batch.md) | In use | `tools/batch.py` picks related functions and writes the map, assembly and a draft from the pinned m2c checkout |
| Find the compilers | Done for game code | [compiler-survey.md](compiler-survey.md), including branch-target alignment. Open: the library region |
| Match check and records | In use | Whole-executable byte match on the PC. Function and data hashes, near misses and compiler warnings checked on the PC and in CI. [Near-miss behaviour](matching.md#near-miss-behaviour-check) checked against the disc on the PC and on fixtures in CI, [VU0 macro code](matching.md#vu0) included |
| [objdiff](matching.md#diffing) | CLI verified | `make objdiff` builds a relocatable target and the normal base for each text piece. All matched functions score 100% in 3.8.3. Windows GUI rebuild still to verify |
| Repo-rule tests | In use | Guard, disc tools, toolchain, subagent wrapper, placeholder names in tools, no README file, doc links. C++ checks cover near-miss comments, `FAKEMATCH`, inline assembly, declarations, type placement, field names, measured offsets, raw offset casts, padding use and numeric program addresses |
| [Merge checks](matching.md#before-a-merge) | In use | `tools/check_all.py` runs the PC checks and records the commit and results in `build/check_all/summary.md` |
| CI | Guard, tools and matches | GitHub-hosted only ([ci.md](ci.md)); the byte match runs on the PC |
| GPT subagent wrapper | In use | `tools/codex/gpt_task.py`; PC setup and the run workflow in [subagents.md](subagents.md) |
| `HANDOFF.md` | On the PC | Machine facts, outside the repository |

## Blockers, biggest first

1. **Global construction and storage.** The [game unit](units.md) has
   one initialiser for all its global objects. A partial initialiser
   cannot match. Compiled `.bss` remains unsupported.
2. **No trusted symbols.** Seven names in `config/symbol_addrs.txt` are
   second-hand. Demo discs of God of War 1 are unchecked for symbol tables or
   map files.
3. **The [library region](libraries.md)** starts with 989snd at
   `0x26B6D0`. Its [compiler survey](compiler-survey.md#the-library-region)
   settles 989snd and ties the Sony libraries, the C library and libsn;
   libgcc, libm and the kernel library stay open.

## Suggested next work

- Follow the vertex packets in `src/game/primInstance.cpp` to `func_001417D8`,
  which builds an item on demand and returns a pointer into a vertex stream.
  `renEEPrimContext::ProcessServer` picks the packet by the last written index.
  The constructor, destructor, frame pair, code setup, stream reservation and
  two buffer builders match.
- The sixth near miss, `PrimInstance::func_001411B8`, builds the packet header.
  The compiler gives the placement address the register used for the allocation
  result and copies the result pointer later in both arms. The stack slots,
  padding and arithmetic at the join match. Without the assert before the two
  halfword stores the compiler shares the last three stores between the paths.
- `PrimInstance::func_001413E8` stays in assembly. A trial differed in 4 of 202
  words. The compiler cleared the last VIF word before the remainder was
  available, the original after storing it. The behaviour check compared 769
  inputs and missed only the zero-divisor trap at +0x240 in both versions.
  A load separates the division from its guard, as in the heap case below.
  To resume, use a getter for the signed part count. After alignment, read
  the packet, take the signed item index modulo 3 and save the unsigned packet
  count. Write the REF and RET codes and addresses, then the count modulo 3
  at 0x1A and the two RET VIF words. Give 0x2AB and the default separate
  returns of zero in the switch for the next VU1 address.
- Follow the three kicks in `src/game/flipPackets.cpp` into the code that
  builds their packets. `func_00143008` can reuse the previous flip packet,
  `func_001431F8` clears both buffers to black and `func_00143620` copies the
  last movie image. Each new packet ends with the FINISH request from
  `func_00140878` and a DMA end tag. The GS interrupt handler `func_00182DD8`
  signals completion to `vid::WaitForDMAComplete` through `D_0029C7D0`.
- The three older near misses, `func_0013D710` and `func_0013DC78` in
  `src/game/heap.cpp` and `func_0013F8E8` in `src/game/packet.cpp`. About
  35,000 shapes with the current options gave no match. In `func_0013D710`,
  one pointer reused for the addresses of `unk38` and `unk3C` brings the 50
  differing words down to 42, and integer links between the entries to 17.
  Nothing else shows such a type, so the source does not use it.
- `func_0013DE28`, which allocates from the top of a heap and stays in assembly. The best
  drafts differ in 11 of 150 words, all where they take a whole block. One of them has the
  original's instruction order, because it computes the address of the word at the pad's
  index before the assert in `HeapBlock::Use`. Only its registers differ: the original keeps
  four times the pad in `$a1`, the draft in `$v0`, and the others move around it. The original
  uses the same registers for most of the values there in `func_0013DC78`, so one answer may
  serve both.
- The behaviour check cannot take such a draft yet. It accepts an unreached trap for a zero
  divisor only directly beside its division, and here the compiler moves five of them away.
  With the draft of the GPT run it compared 471 inputs without a difference but missed
  those five traps.
- A fourth near miss, `func_00188688` in `src/game/movie.cpp`, differs in 18 of
  108 words, all where it computes the free space from the play position. An
  assert between the remainder and the rounding brings the end of that part
  into order. The best of about 122,000 shapes still differs in 14 words, and
  its extra asserts and variables have no other evidence, so the source leaves
  them out.
- A fifth near miss, `func_0013EFF0` in `src/game/packet.cpp`, has the original's
  instructions and registers, but 17 of 315 words stand in another order, all where it
  writes the GIF tag. The original loads the two masks before it stores the loop size
  and the tag's address, the draft after the whole tag. About 45,000 shapes gave no
  match. An assert after those two stores brings the masks forward and leaves
  about nine words out of place. Masks in a union also bring them forward. Nothing else
  shows either, so the source uses neither.
- Reach every path of `func_00137AF8`. It is `func_00137508` with one more
  test, and its draft differs in 39 of 388 words. The check compared 1,260
  inputs without a difference but missed 7 instructions. They need a mask word
  with only bit 31 left, and an element whose parent was computed just before
  it. The draft waits for that.
- To match `func_00137AF8`, find what lengthens its main loop. With a plain copy
  of the array pointer it matches in a trial once dead code that the compiler
  removes later adds about 120 instructions. 60 are too few. So the original's
  helpers probably expand to more code there. Splitting the vector arithmetic
  into one helper for each instruction adds 16, and all the shapes tried that
  keep `func_00137508` matched add at most 28.
- Give `ServerItem` a base with the tag and the server's link but no magic word.
  `PlayingSound` (`include/game/soundEmitter.h`) has only those two, so the
  source casts it where the server slots take a `ServerItem *`.
- Teach `tools/cxx_scan.py` templates. `Class_002C2B38` and `Class_002C0700`
  have a base each with the same methods over different items, probably one
  template. The tools refuse templates, so the source writes the two bases as
  separate plain classes. The bases of their managers are another such set:
  `ItemServerManager`, `ContextServerManager` and `Class_002C3040` (partly in assembly).
  So are the bases of the managers' groups: `Class_002C2A78` (still in
  assembly), `Class_002C3120` and `Class_002C2F80`. The array
  `Class_002BF448` and its base `Class_002C2E18` were probably templates too:
  16 and 8 other functions have the code of their destructors.
- Add game functions that share strings or use out-of-line inline
  functions. Check their placement against the disc.
- The library region, after the game (spriteice's choice on 2026-12-24):
  identify the SDK 3.0 and 989snd modules, cut units at
  module boundaries, and name them from the SDK.
- Symbols: check the God of War demo discs for symbol tables or map files.
- The 669 game functions that use VU0 macro instructions (COP2). They hold
  35% of the game's instructions, and the near-miss check
  [runs them](matching.md#vu0). None starts a VU0 microprogram. The
  same short sequences recur (dot and cross product, normalise, matrix times
  vector). `include/game/vector.h` has the first inline helpers for them.
- Compare VU0 scratch registers in the behaviour check only where a caller
  or callee can see them. Until then, a near miss with VU0 code passes only
  if the compiler picks the original's registers.
