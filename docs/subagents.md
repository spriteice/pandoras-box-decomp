# GPT subagents

A GPT subagent is Codex CLI on the PC, run unattended on the person's ChatGPT
plan (never an API key) by `tools/codex/gpt_task.py`. A subagent cannot
commit, push, reach GitHub or use the network; the Claude thread does all of
that.

## The wrapper

```bat
py -3.12 -I tools\codex\gpt_task.py --cd <worktree> --task <brief.md> --out <new run folder> [--add-dir <dir>]... [--read-only]
```

- Removes API-key variables from the environment.
- Copies `tools/codex/profile.toml` (or `--profile`) to `config.toml` in the
  project's own Codex home, `GOW_CODEX_HOME` (default `%USERPROFILE%\.codex-gow`),
  so a run never uses the person's personal Codex settings.
- Refuses to run unless `codex login status` says ChatGPT.
- Puts the fixed preamble (`tools/codex/preamble.md`) before the brief.
- Runs `codex exec` in a workspace-write sandbox (read-only with
  `--read-only`), with no network.
- The run folder receives `prompt.md`, `events.jsonl`, `stderr.log`,
  `last.md` (the report) and `work/`. Only one summary line is printed.

Run it in the background, and read only `last.md` and the summary. A run
typically takes 40 to 120 minutes.

## Setup on the PC

1. Point `GOW_CODEX` at the Codex CLI bundled with the Codex app (or put
   `codex` on `PATH`).
2. Sign the project's Codex home in with ChatGPT once:
   `set CODEX_HOME=%USERPROFILE%\.codex-gow` then `codex login`.
3. `codex login status` with that `CODEX_HOME` must say ChatGPT.
4. The subagent's sandbox user cannot reach the person's `py` or venv, so
   subagents get their own venv, built from a system-wide Python 3.12 with
   `config/requirements.txt`.
5. The profile here sets the model, effort, approval policy, sandbox and no
   network. Settings that turn off the browser, computer use, plugins,
   memories and sub-agents depend on the Codex version: copy them from the
   profile the earlier project uses.
6. Add the auto-mode allow entry for subagent runs ([pc.md](pc.md)).

## Skeleton of a brief

1. **Header comment:** which batch, which branch, which run of the batch.
2. **Goal in one line:** the address range and what it contains.
3. **Starting state:** the worktree and branch, that `disc/` holds the
   executable and `asm/` is split, the commit it starts from.
4. **Rules to read first:** `AGENTS.md`, `docs/contributing.md`,
   `docs/matching.md`, `docs/compiler-survey.md`, `docs/units.md`. Restate
   the ones this batch is likely to trip: warnings fail the build, addresses
   are symbols, tools change only with a test, commands run through
   `tools/limit.sh`.
5. **What to do:** the unit's name and range, exactly which part this run
   matches, where the leftover assembly goes, where the data stays.
6. **Claude's reading of each file:** the functions and data in code order,
   what each appears to be, who calls them, which data they read, with an
   instruction to disagree in the report wherever the code says otherwise.
   The survey and the cutting rules win over this reading.
7. **Where to look:** the map folder and its reports, and the previous runs'
   notes (read them, copy nothing from them into the repository).
8. **Conventions to follow:** neighbouring units that show the style,
   headers to reuse, the placeholder-name rules.
9. **Done means:** each unit cut, each function matched or a commented near
   miss, compiler chosen by the rule, records written, checks run and their
   output summarised.
10. **Report format:** what matched and what did not, the counts, any tool
    change, any allow-list entry with its `why`, any disagreement with the
    brief, and a handoff note for the next run.
