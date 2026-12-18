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
wsl -d gow-decomp --cd <worktree> -- env GOW_CPUS=0-3 sh tools/limit.sh python3 -I tools/codex/gpt_task.py --cd <worktree> --task <brief.md> --out <new run folder> [--read-only]
```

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

`HANDOFF.md` on the PC lists the installed versions and paths.

1. In the distro: `apt-get install bubblewrap`; Codex CLI's Linux release
   (`codex-x86_64-unknown-linux-musl.tar.gz`) and its code-mode host from
   the same release (`codex-code-mode-host-x86_64-unknown-linux-musl.tar.gz`),
   each checked against the SHA-256 GitHub publishes, unpacked side by side
   under `/opt/codex/<version>/` as `codex` and `codex-code-mode-host`, with
   `/opt/codex/current` pointing at it. Upgrade both together.
2. The patched wibo: `tools/wibo/build.sh` (run as root in the distro)
   fetches wibo's release archive, checks its SHA-256, applies
   `tools/wibo/no-dump.patch` and installs the 64-bit build. It needs
   `apt-get install --no-install-recommends g++ cmake clang libclang-dev lld
   llvm linux-libc-dev-i386-cross libc6-dev-i386 python3-venv
   ca-certificates`. A rebuild need not give the same bytes (link-time
   optimisation, build ids), so `HANDOFF.md` records the installed binary's
   SHA-256; what counts is that its objects match Wine's byte for byte.
3. `~/.codex-gow/deny.txt` in the distro, as above.
4. Sign the project's Codex home in with ChatGPT once (the person does this):
   `wsl -d gow-decomp -- env CODEX_HOME=/root/.codex-gow /opt/codex/current/codex login --device-auth`.
5. Add the auto-mode allow entry for subagent runs ([pc.md](pc.md)).

## A run from a cloud thread

A cloud thread cannot read the PC's files, so it drives a run through a
Remote Control session on the PC:

1. The thread writes the brief; the session saves it under `scratch\runs\`,
   outside the worktree, starts the run in the background and reports the
   first event line.
2. A run sends the brief and the files it reads to OpenAI, so the PC's
   permission check asks the person to approve each run in their own words.
   Downloads, commits and pushes on the PC can ask too: name the step and
   its target when asking.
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
