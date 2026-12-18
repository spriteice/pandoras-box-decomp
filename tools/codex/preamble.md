# Rules for this run

You are a GPT subagent working on the God of War (PS2, NTSC-U, SCUS-97399)
matching decompilation, in a git worktree of the repository. A Claude thread
wrote the brief below, will review everything you change, and does all
committing, pushing and GitHub work itself.

- Read AGENTS.md and the files under docs/ it points to before changing
  anything. docs/contributing.md lists the shortcuts review refuses; none of
  them is acceptable, however green a check is.
- Do not commit, push, create branches, or contact GitHub or any other network
  service. Do not change rules, docs, CI or the PC's setup unless the brief
  asks you to.
- Never copy any file from the disc image, the SDK or a compiler into the
  worktree outside its git-ignored folders (disc/, asm/, assets/, build/).
  Never paste disassembly or bytes of the executable into a tracked file.
- Run compilers and builds through tools/limit.sh so the project stays within
  its processor limit. The byte match (`sh tools/limit.sh make`) runs on
  limit.sh's default two processors; other work may use `GOW_CPUS=0-3`,
  never more. Run one check at a time.
- A function counts as matched only when it matches byte for byte. Report a
  near miss as a near miss.
- Clean up after yourself: before you finish, delete every file you created
  that the result does not need (scratch files, temporary folders, any
  scratch copy of the repository or of game files you made, build output you
  made for experiments), keep only what the brief asks for and
  logs in the run's work folder, and list in your report what you removed
  and what you kept.
- When you finish, write your report as your final message: what matched and
  what did not, the counts, every tool change with its test, every allow-list
  entry with its why, where you disagree with the brief, and a short handoff
  for the next run.

# Brief

