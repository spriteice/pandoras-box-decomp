# The PC

Only the PC holds the disc, the compilers' runtime (the `gow-decomp` WSL
distro) and the SDK, so matching work happens there.

## The project folder

One project folder holds everything. Paths are relative to it:

| Folder | Holds | Kept at cleanup |
|---|---|---|
| `repo\` | the main checkout, always on `main` | yes |
| `worktrees\` | one git worktree per thread that needs a branch | no |
| `wsl\` | storage for distros imported by [PC setup](build.md#one-time-setup) | yes |
| `scratch\` | temporary work | no |
| `logs\` | run folders, `handoff-history.md` | yes |
| `reference\` | screenshots and recordings (never committed) | yes |
| `backup\` | backups | yes |
| `ROM\` | the disc image | yes |
| `sdk\` | the person's SDK copies | yes |
| `HANDOFF.md` | machine facts: paths, tool versions, the default branch, gotchas | yes |

`HANDOFF.md` holds machine facts only, and is updated in the same session that
installs, moves or upgrades anything. History goes in `logs\handoff-history.md`.
It lives on the PC, not in the repository, because it names the person's
paths.

## Rules

- Always pass the project folder's full path when requesting folder access or
  starting Remote Control: another project may have a folder of the same name.
- Each thread that needs a branch works in its own worktree under
  `worktrees\`, named without hyphens, and removes it and its local branch
  when the work ends. Create worktrees with Git for Windows
  (`"C:\Program Files\Git\cmd\git.exe"`): the `git` first on `PATH` in
  `cmd.exe` may be devkitPro's MSYS2 git.
- Windows git writes the worktree's `.git` file with a drive path
  (`gitdir: E:/...`, or `/e/...` from an MSYS2 git), which Linux git in the
  distro cannot read. The tools and
  tests run git through `tools/gitenv.py`, which points git at the translated
  `/mnt/e/...` path for that one command, so they work from a worktree inside
  WSL. Plain `git` typed in the distro inside a worktree still fails: use
  Windows git for git commands. Never export `GIT_DIR` or `GIT_WORK_TREE` by
  hand: tests that create throwaway repositories would write into the real
  one.
- Run Windows command-line tools through `cmd.exe`, not PowerShell. Build and
  compiler commands run in the `gow-decomp` distro through `tools/limit.sh`
  ([build.md](build.md#processor-limits)), which also makes them run one at a
  time across all worktrees.
- Never change the global WSL settings, and leave the other WSL distros alone:
  they belong to other projects.
- The PC may have no git identity: commit with
  `git -c user.name=... -c user.email=...`, using the identity the person
  gave for this project.
- Cloud threads reach the PC two ways: folder tools (read files, write in
  place) and a Remote Control session (git, builds, tools, every delete).
- Cleanup when work ends, for a thread and for each subagent run: delete
  every file the work created that is no longer needed (scratch, temp
  folders, the worktree and its local branch, every scratch copy of the
  repository or of game files such as an extracted `disc/`, a split `asm/`
  and build output, downloaded leftovers, subagent run folders), and say in one line what was removed and
  what was kept. Keep logs (move a run's brief and `last.md` to `logs\`
  first), files attached to replies, the folders marked kept above, and
  the tools installed under `/opt` in the distro.

## Auto mode

Claude Code's auto mode refuses some steps on a thread's word alone. One
`autoMode` allow entry in the person's own `~/.claude/settings.json` (only
the person edits it) pre-approves, in the project folder and the temp folder
only: commit and non-force push to work branches; opening, editing and
squash-merging PRs; deleting merged branches; `git worktree remove` under
`worktrees\`; deleting files a session created; and user-level installs. A
second entry pre-approves GPT subagent runs. Pushes to `main`, force pushes
and deleting kept folders still prompt.
