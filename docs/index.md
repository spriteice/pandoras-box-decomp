# God of War (PS2) decompilation: documentation

A matching decompilation of **God of War** (2005, PS2), NTSC-U `SCUS-97399`.
The repository holds only source we write, tools, configuration and these
documents. It contains no game data: you need your own disc.

Everything about the project is recorded here. The repository has no README
file anywhere, and `tools/check_repo.py` refuses one; `AGENTS.md` and
`CLAUDE.md` only point here.

| Document | What it covers |
|---|---|
| [agents.md](agents.md) | Roles, the cycle for one batch of work, the review list. Read first. |
| [contributing.md](contributing.md) | The rules for every change, and the shortcuts review refuses |
| [target.md](target.md) | The disc and the executable |
| [build.md](build.md) | Setting up the PC, splitting, building, adding a function |
| [toolchain.md](toolchain.md) | Every tool and how it is pinned |
| [compiler-survey.md](compiler-survey.md) | Which compiler and flags built the game, and the evidence |
| [units.md](units.md) | The executable's translation units: the game is one, the libraries many |
| [libraries.md](libraries.md) | Identify library modules, objects and function names from local archives |
| [batch.md](batch.md) | Pick related functions and prepare a map, assembly and first draft |
| [refmap.md](refmap.md) | Map callers, data, strings and tables to plan units and briefs |
| [classes.md](classes.md) | Trace vtable installs, inspect base chains and check class names |
| [matching.md](matching.md) | What counts as matched, near misses, match records |
| [ci.md](ci.md) | GitHub Actions, and what runs on the PC instead |
| [subagents.md](subagents.md) | Running GPT subagents with `tools/codex/gpt_task.py` |
| [pc.md](pc.md) | The project folder on the PC, worktrees, limits, cleanup |
| [status.md](status.md) | Where the setup stands, open blockers, next work |
