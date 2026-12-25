# Rules for agents

Every agent, Claude or GPT, reads this file and [contributing.md](contributing.md)
before changing anything. The rules were carried over from an earlier
matching decompilation (a Dreamcast game, SH-4) and adapted to the PS2's
Emotion Engine (R5900) and SN Systems ee-gcc.

## Roles

Claude plans, reasons and reviews. GPT subagents (Codex CLI on the PC) do the
cutting, matching and tool changes. Nobody but the person adds, removes or
reorders plan items.

| Role | Does | Never does |
|---|---|---|
| Person | Owns the plan, approves exceptions, decides what the project is | |
| Claude thread | Plans and maps a piece of an item, writes the reasoning into a brief, reviews the result, reruns the checks, commits, pushes, opens and merges the PR, watches CI | Matches large batches by hand when a subagent can |
| GPT subagent | Cuts, surveys and matches units, writes C++, changes tools and tests, runs measurements, in the thread's worktree, then reports in `last.md` | Takes an item, comments on GitHub, commits, pushes, changes rules or CI on its own |
| Coordinator (the project chat's Claude) | Starts threads, answers for the person's earlier decisions | |

A Claude thread does work itself only for fixes after review, work too small
to brief, decisions, anything needing GitHub or the network, and when the PC
is not available.

## One batch, start to finish

1. **Claim.** Label the item's issue `agent:claude` and comment
   `Claimed by Claude, branch <branch>`. Never start an item whose issue
   already has that label, or plan work that has no issue. Game code is
   claimed [by the batch](#two-matching-threads) instead.
2. **Plan and map.** Start with [`tools/batch.py`](batch.md). It uses
   `tools/refmap.py` to build the [reference map](refmap.md).
   Take the batch it picks, claim it, and inspect starts and sizes, callers,
   data, rodata, bss, jump tables and vtables. The subagent's map goes in
   `build/batch/XXXXXXXX/map.txt` in the worktree.
3. **Brief.** Write it for a colleague who knows only the repository: which
   files and addresses, your reading of each part, the traps, what done looks
   like, which checks to run. Each run starts fresh, so a follow-up is a new
   brief that says what the last run left. Use the brief skeleton in
   [subagents.md](subagents.md).
4. **Run.** Start `tools/codex/gpt_task.py` in the background in the thread's
   worktree. Read only `last.md` and the wrapper's summary.
5. **Review** against the list below. Fix what falls short and commit.
   Rerun every check on the PC with
   `sh tools/limit.sh python3 tools/check_all.py`. Rerun after any fix.
6. **PR.** Push the tested commit. Put `build/check_all/summary.md` and
   `Part of #<n>` (never `Closes`) in the PR. Watch CI on its head.
   Squash-merge when CI is green and the PC's byte match passes, both on a
   head that [contains the current `main`](#two-matching-threads).
7. **Close the loop.** Comment on the issue with what merged and what is left,
   remove the label if no claim is open, update the plan's facts, write a handoff note for the next batch, clean up
   (delete everything the batch created that is no longer needed, keep logs
   and still-relevant files, and report in one line what was removed and
   kept; [pc.md](pc.md)), and start a fresh session.

Batches may follow each other without asking the person
([approved on 2026-12-23](subagents.md#a-run-from-a-cloud-thread)). Stop and
ask when a check fails for a reason the batch cannot fix, when fewer than half
of a batch's functions match, or when a rule or a tool would have to be
loosened.

### Two matching threads

At most two threads match game code at the same time, in separate areas.
spriteice approved this on 2026-12-25, with GPT runs still one at a time and
the processor limits unchanged. The coordinator gives each thread its area,
an address range such as one `[[first]]` range of
[batch.toml](../config/batch.toml).

- **Claims are comments on the game-code issue (#19), one for each batch.**
  A comment that starts with `Claimed by Claude` is an open claim until a PR
  from the branch it names merges. The label only says that the issue is
  being worked on. Its presence does not stop a second thread, and its
  absence does not close a claim.
- **Claim a batch:** read the open claims. With two open, stop and tell the
  coordinator. Otherwise pick with `--within` your area and `--claimed` the
  other claim's functions ([batch.md](batch.md#beside-another-thread)). Then
  comment `Claimed by Claude, branch <branch>`, the area, the picker's
  `Functions:` line, and the classes and source files the batch will change.
  Set the label.
- **Read the claims again after commenting.** If two overlap, the earlier
  comment keeps its batch and the later thread releases its own and picks again.
- **Keep apart.** Pick again if both batches would add to the same class or
  source file. When a batch grows, for example by the inline virtuals of a
  vtable, check the other claim and add the functions to yours first. If the
  other thread has claimed one, leave it to that thread: declare it and keep
  it in assembly, or take another batch if the match needs its body.
- **Expect to wait for the PC.** A GPT run holds the check lock for 40 to 120
  minutes, and every command under `tools/limit.sh` in any worktree waits for
  it, a second run included. Start such commands in the background. Never set
  another `GOW_LOCK` or stop the other thread's command. Read, brief and
  review in the meantime.
- **Merge onto the current `main`.** If `main` has moved, merge it into the
  branch. Resolve each conflict by meaning, regenerate the
  [match records](matching.md#match-records) and the
  [progress table](status.md#progress) with their tools, and recount the
  totals in the docs. Then rerun `tools/check_all.py` and wait for CI on the
  new head. After the squash merge, fetch: `git diff <head> origin/main` must
  be empty. If it is not, the other thread merged in between, so run
  `tools/check_all.py` on `main` at once.
- **Release:** the merge closes the claim. To give up a batch, edit the first
  line of its claim to `Released by Claude, branch <branch>`. Remove the label
  only when no claim is open.
- **Shared records:** name a batch's handoff note after its start address, and
  read the plan's facts again just before changing them.

Brief work in pieces worth a run (a batch of functions, not one), because
every run spends the person's ChatGPT plan.

## The review list

Applied to every subagent change before committing, and to every PR before
merging.

1. **Scope:** it does what the brief and issue ask, and touches rules, docs,
   CI or the PC's setup only if asked.
2. **Results:** the checks you reran, and CI on the head that merges, agree
   with the report, the PR text and the diff.
3. **No shortcut** ([contributing.md](contributing.md#shortcuts-review-refuses-however-green-ci-is)):
   read the C++ of every new match and near miss for steering and changed
   behaviour; read every tool change for special cases.
4. **Near misses:** each comment says truly how its code differs; a function
   that matched before and is now a near miss says why.
5. **Exceptions:** each new entry in `config/compiler_warnings.toml`,
   `config/inline_asm.toml` or any other allow-list, and each compiler choice,
   follows its rule and has a `why` that holds against the original. A
   compiler exception names the person's approval.
6. **Tools:** each change has a test that fails without it; any survey used
   the compiler and settings its claim is about.
7. **Names and constants:** placeholders until understood, renames in
   `config/`, unknown literals left as literals.

## Sessions

- A session ends after each merged PR or at about 150k tokens, with a handoff
  note written first (on the item's issue, or in the project's handoff files).
- Long output (logs, decompiles, diffs) goes to a file; read the summary with
  `grep` or `tail`. Tools print only problems and totals, with `--verbose` for
  the full list where a tool offers it.
- Read what you need from the PC before starting a Remote Control session:
  starting one can turn the thread's folder tools off.
