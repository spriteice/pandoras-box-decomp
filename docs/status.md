# Status

Where the project setup stands, the open blockers, and the work suggested
next. The plan itself is private; this page says what is pending in words.

## Setup steps

| Step | Status | What exists / what is missing |
|---|---|---|
| Repository | Done | Public on GitHub, default branch `main`, work on `claude/<topic>` branches |
| Rules | Done | [agents.md](agents.md), [contributing.md](contributing.md); `AGENTS.md` and `CLAUDE.md` point to them. No README file |
| Guard | Done | `tools/check_repo.py`, `config/guard.toml`, `config/disc_files.toml` (all 15 disc files), `.githooks/pre-push`, the `guard` CI job |
| Verify the disc, copy the executable | Done | `tools/extract_disc.py` checks the executable against `config/executables.toml`; `tools/hash_disc.py --check` checks the whole disc |
| Pin every tool | Done for compilers and Python | `config/toolchain.toml` (SHA-256 per archive and per game-compiler file), `config/requirements.txt` (hashes). apt packages are checked by version prefix only |
| Split and relink | Done | splat and GNU ld; the executable relinks to its SHA-1 |
| Find the compilers | Done for game code | [compiler-survey.md](compiler-survey.md). Open: branch-target alignment, and the library region |
| Match check and records | Partial | Whole-executable byte match on the PC. Per-function hashes, near misses and compiler warnings checked on the PC and in CI. No objdiff or behaviour check yet ([matching.md](matching.md)) |
| Repo-rule tests | Partial | Guard, disc tools, toolchain, subagent wrapper, placeholder names in tools, no README file, doc links. Declarations, types, near-miss comments and the inline-assembly allow-list are not checked yet |
| CI | Guard, tools and matches | GitHub-hosted only ([ci.md](ci.md)); the byte match runs on the PC |
| GPT subagent wrapper | In use | `tools/codex/gpt_task.py`; PC setup and the run workflow in [subagents.md](subagents.md) |
| `HANDOFF.md` | On the PC | Machine facts, outside the repository |

## Blockers, biggest first

1. **Branch-target alignment.** 30% of game functions contain a branch target
   the original padded to 8 bytes, which no tool here reproduces
   ([compiler-survey.md](compiler-survey.md#open-branch-target-alignment)).
   The fallback is a toolchain exception and needs the person's approval.
2. **`.rodata` and `.data` are not split with the code.** Functions with jump
   tables or other rodata cannot go into the build. Two matched switch
   functions are waiting on this.
3. **Unit boundaries are unknown.** The four `cpp` segments are single
   functions ([units.md](units.md)).
4. **No trusted symbols.** Eight names in `config/symbol_addrs.txt` are
   second-hand. Demo discs of God of War 1 are unchecked for symbol tables or
   map files.
5. **`ringBuffer::GetBytes`** stops at 39 of 52 instructions.
6. **The library region** (989snd, libkernel and the rest of the SDK) was
   built with another compiler and is not surveyed.

## Known rule debt

The four files in `src/` predate the rules: each declares the types and
functions it uses locally instead of including one header under
`include/game/`, and padding fields are named `m_pad` rather than
`pad<OFFSET>`. Moving them to shared headers must be followed by a byte match
on the PC.

## Suggested next work

- One-command setup: a script that creates the WSL distro, installs packages
  and pinned compilers, and builds the venv.
- Branch-target alignment: find the rule or the tool.
- Split `.rodata` and `.data` with the code, so a unit carries its own data.
- Add objdiff for comparing functions.
- The library region: identify the SDK 3.0 and 989snd modules, cut units at
  module boundaries, and name them from the SDK.
- Symbols: check the God of War demo discs for symbol tables or map files.
