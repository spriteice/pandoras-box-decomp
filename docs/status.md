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
| `game_code` | `0x00100200`-`0x0026b6d0` | 7 / 5,926 | 0 | 752 / 1,488,080 | 0.05% |
| `library` | `0x0026b6d0`-`0x0029bba4` | 0 / 900 | 0 | 0 / 197,844 | 0.00% |
| All of `.text` |  | 7 / 6,830 | 0 | 752 / 1,686,436 | 0.04% |

| Data section | Ranges matched | Bytes matched | Share |
|---|---:|---:|---:|
| `.data` | 0 / 1 | 0 / 87,808 | 0.00% |
| `.rodata` | 3 / 7 | 320 / 89,368 | 0.36% |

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
| [Unit data](units.md#splat-segments) | Done | Units can link their own `.rodata` and `.data`. Three switch tables link from compiled objects |
| [Reference map](refmap.md) | Done | `tools/refmap.py` maps the split and checks call and reference targets against compiled objects |
| [Classes](classes.md) | In use | `tools/classes.py` recovers installers, base chains and allocation sizes and checks `config/classes.toml` |
| Find the compilers | Done for game code | [compiler-survey.md](compiler-survey.md), including branch-target alignment. Open: the library region |
| Match check and records | In use | Whole-executable byte match on the PC. Function and data hashes, near misses and compiler warnings checked on the PC and in CI. [Near-miss behaviour](matching.md#near-miss-behaviour-check) checked against the disc on the PC and on fixtures in CI. VU0 code is refused |
| [objdiff](matching.md#diffing) | CLI verified | `make objdiff` builds a relocatable target and the normal base for every source. All seven functions score 100% in 3.8.3. Windows GUI rebuild still to verify |
| Repo-rule tests | Partial | Guard, disc tools, toolchain, subagent wrapper, placeholder names in tools, no README file, doc links. C++ checks cover near-miss comments, the inline-assembly allow-list, declarations, type placement, field names and measured offsets. Relocation checks for address literals are pending |
| CI | Guard, tools and matches | GitHub-hosted only ([ci.md](ci.md)); the byte match runs on the PC |
| GPT subagent wrapper | In use | `tools/codex/gpt_task.py`; PC setup and the run workflow in [subagents.md](subagents.md) |
| `HANDOFF.md` | On the PC | Machine facts, outside the repository |

## Blockers, biggest first

1. **The game is one translation unit**
   ([units.md](units.md#the-game-is-one-translation-unit)). Pieces of it
   compile and match on their own, but shared strings, vtables and inline
   functions reach their places only when it builds as one file. The build
   cannot do that yet.
2. **No trusted symbols.** Eight names in `config/symbol_addrs.txt` are
   second-hand. Demo discs of God of War 1 are unchecked for symbol tables or
   map files.
3. **`ringBuffer::GetBytes`** stops at 39 of 52 instructions.
4. **The [library region](libraries.md)** starts with 989snd at
   `0x26B6D0`. Its [compiler survey](compiler-survey.md#the-library-region)
   settles 989snd and ties the Sony libraries, the C library and libsn;
   libgcc, libm and the kernel library stay open.

## Suggested next work

- Build the game as one translation unit from the files under `src/`, with
  the original assembly standing in for what is not decompiled yet.
- The library region: identify the SDK 3.0 and 989snd modules, cut units at
  module boundaries, and name them from the SDK.
- Symbols: check the God of War demo discs for symbol tables or map files.
- VU0 in the behaviour check: 668 game functions use VU0 macro
  instructions (COP2), which the interpreter refuses, so a near miss among
  them cannot pass the [near-miss behaviour check](matching.md#near-miss-behaviour-check)
  yet. `tools/r5900.py --survey` counts them.
