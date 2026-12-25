# GPT subagents

A GPT subagent is Codex CLI on the PC, run unattended on the person's ChatGPT
plan (never an API key) by `tools/codex/gpt_task.py`, in the `gow-decomp`
WSL distro. A subagent cannot
commit, push, reach GitHub or use the network; the Claude thread does all of
that.

## Where it runs, and why

Codex runs inside the `gow-decomp` WSL distro, the Linux build of Codex CLI
with its own Linux sandbox (bubblewrap), so a subagent has the same tools as
the build: the compilers, make, binutils and `tools/limit.sh`. Two other ways
were tried and fail:

- Codex on Windows: its sandbox cannot reach WSL at all, and cannot start
  the SN compiler natively (its programs have a fixed image base, which the
  Windows sandbox refuses to load).
- Wine inside the Linux sandbox: the sandbox kills every 32-bit Linux
  process, and the distro's Wine is one.

So inside the sandbox the Win32 compiler runs under
[wibo](https://github.com/decompals/wibo)'s 64-bit build instead of Wine
(`GOW_WIN32_RUNNER`, read by the Makefile and the check tools). Its objects
are byte-identical to Wine's. The wibo the subagent uses is built from
source with one patch, `tools/wibo/no-dump.patch`: at start wibo forks a
child to see which way of setting up 32-bit threads works, the sandbox kills
that child as intended, and without the patch WSL writes a 1.1 GB crash dump
of it to Windows for every compiler start.

## The wrapper

From the worktree, in the distro, under `tools/limit.sh` on four processors:

```bat
wsl -d gow-decomp --cd <worktree> -- env GOW_CPUS=0-3 GOW_WIN32_RUNNER=/opt/wibo/1.2.0-gow/wibo-x86_64 sh tools/limit.sh python3 -I tools/codex/gpt_task.py --cd <worktree> --task <brief.md> --out <new run folder> [--read-only]
```

`GOW_WIN32_RUNNER` names the patched wibo (`patched_dir` in
`config/toolchain.toml`). The wrapper does not set it, and without it the
tools start Wine, which the sandbox kills.

- Holds the check lock for the whole run, so no other local check runs at
  the same time; the checks the subagent runs through `limit.sh` share it.
- Refuses the main checkout: a run works in the thread's own worktree.
- Removes API-key variables from the environment, and refuses to run unless
  `codex login status` says ChatGPT.
- Writes `config.toml` in the project's own Codex home, `GOW_CODEX_HOME`
  (default `~/.codex-gow` in the distro), from `tools/codex/profile.toml`
  plus each permissions profile's filesystem rules: the run's work folder
  (writable), the distro's shared `/tmp`, the Codex home itself and every
  folder in `deny.txt` (denied). `deny.txt` sits in the Codex home, one
  absolute path per line: the disc image, the SDK, the reference folder,
  backups, other projects and the Windows user folder. It names the person's
  paths, so it stays on the PC; a run is refused without it.
- Never passes `--sandbox`, which would make Codex ignore the permissions
  profile, nor `-c` overrides. `config.toml` names the profile the run
  uses: `gow-subagent` writes only the worktree and the run's `work/`;
  `gow-reader` (`--read-only`) writes nothing. Neither has the network.
- Refuses to run unless `codex-code-mode-host` sits beside the real Codex
  executable. Codex runs every tool call through it; without it each call
  fails while `codex exec` still exits 0.
- Sets `TMPDIR` to the run's `work/tmp/`.
- Puts the fixed preamble (`tools/codex/preamble.md`) before the brief.
- The run folder receives `prompt.md`, `events.jsonl`, `stderr.log`,
  `last.md` (the report) and `work/`. One summary line is printed, with the
  tool calls made, Codex's own errors and the tokens used. A run with Codex
  errors (error items, failed turns) exits 1 even when Codex exits 0.
- Codex warns that it cannot resolve the worktree's `.git` file, which holds
  the Windows path Windows git wrote. That is harmless: the subagent's git
  commands find the repository through `GIT_DIR` and `GIT_WORK_TREE`.

Run it in the background, and read only `last.md` and the summary. A run
typically takes 40 to 120 minutes. Afterwards move the brief and `last.md`
to `logs\` and delete the run folder ([pc.md](pc.md)).

## Setup on the PC

Run the [one-time setup command](build.md#one-time-setup) from Windows.
`HANDOFF.md` on the PC lists installed versions and paths.

- Setup installs bubblewrap for the sandbox and verifies both Codex archives
  against their release SHA-256 pins. The CLI and code-mode host go side
  by side in `/opt/codex/<version>/`. Setup switches `/opt/codex/current`
  once both are ready. Upgrade them together.
- The patched wibo build (`tools/wibo/build.sh`) checks the release archive,
  applies `tools/wibo/no-dump.patch` and installs the patch beside the
  64-bit binary so setup can detect changes. The build needs g++, cmake,
  clang, libclang-dev, lld, llvm, linux-libc-dev-i386-cross, libc6-dev-i386,
  python3-venv and ca-certificates. Link-time optimisation and build IDs can
  change the binary's hash. Record it in `HANDOFF.md` and verify the objects
  against the same match records as Wine and the official wibo.
- The sandbox can read `/opt`, so a subagent can [split](build.md#extract-and-split)
  with `/opt/venv/bin/python` inside the distro.
- Setup creates `~/.codex-gow/deny.txt` if absent, covering the Windows user
  folder, root's SSH folder and the project's ROM, SDK, reference and backup
  folders. Review it and add other projects and any extra private paths.
  Setup reports missing entries in an existing file and preserves it.

The person signs the project home in once using ChatGPT. Run the command
printed by setup from the checkout root. With the defaults it is

```bat
wsl -d gow-decomp -u root -- sh tools/limit.sh env CODEX_HOME=/root/.codex-gow /opt/codex/current/codex login --device-auth
```

The person also adds the [auto-mode entry for subagent runs](pc.md#auto-mode).

## A run from a cloud thread

A cloud thread cannot read the PC's files, so it drives a run through a
Remote Control session on the PC:

1. The thread writes the brief; the session saves it under `scratch\runs\`,
   outside the worktree, starts the run in the background and reports the
   first event line.
2. A run sends the brief and the files it reads to OpenAI. On 2026-12-23
   spriteice approved the runs of all matching batches from then on, one run
   at a time, so a thread starts them without asking. With
   [two matching threads](agents.md#two-matching-threads) the lock keeps it to
   one: the second run waits for the first to end before Codex starts. It
   [stops and asks](agents.md#one-batch-start-to-finish) in the cases listed
   there. The PC's permission check can still stop a run, a download, a
   commit or a push: name the step and its target when asking.
3. When the run ends, the session sends the summary line, the exit code and
   `last.md`, then the changed files verbatim for review, each labelled with
   its path (generated data as a sample and counts). Nothing goes to GitHub
   before the thread has reviewed it: the repository is public.
4. After review the session commits the draft in the worktree, saying in the
   message that a GPT subagent wrote it from Claude's brief, and pushes it.
   The thread's fixes follow as its own commits; the session fetches them
   and runs the checks on the PC.
5. The brief, `last.md` and the run's logs move to `logs\`, and the run
   folder is deleted ([pc.md](pc.md)).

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
7. **Where to look.** Give the [batch folder](batch.md) under
   `build/batch/` with its map and assembly. The draft is a lead. Write
   fresh source without copying its casts or `goto`s. Read the previous
   runs' notes and copy nothing from them into the repository.
8. **Conventions to follow:** neighbouring units that show the style,
   headers to reuse, the placeholder-name rules.
9. **Done means:** each unit cut, each function matched or a commented near
   miss, compiler chosen by the rule, records written, checks run and their
   output summarised.
10. **Report format:** what matched and what did not, the counts, any tool
    change, any allow-list entry with its `why`, any disagreement with the
    brief, and a handoff note for the next run.
