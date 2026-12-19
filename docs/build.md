# Building

The PC holds the disc and runs everything that touches it: extracting the
executable, splitting it, and the byte match. GitHub Actions runs only what
needs no game data ([ci.md](ci.md)).

## Processor limits

Other projects share the PC and the WSL VM, so this project never changes the
global WSL settings (`.wslconfig`). Instead every command in the `gow-decomp`
distro runs through `tools/limit.sh`, which pins it to this project's
processors:

- the byte match (`make`) runs on at most **two** processors: the default
  (`GOW_CPUS=0-1`, `GOW_JOBS=2`);
- anything else in the distro, such as a compiler survey, may use at most
  **four**: `GOW_CPUS=0-3`. `limit.sh` refuses a wider set.
- local checks run **one after another, never at the same time**: `limit.sh`
  holds a lock (`/tmp/gow-decomp.lock` in the distro) while its command runs,
  and a second command waits for the first to finish. This covers every
  worktree, since they all run in the one distro.

## One-time setup

With WSL 2, Git for Windows and Python 3.12 (`py -3.12`) available, run
this from the checkout root in `cmd.exe`. Replace `<project folder>` with
the full path to the [project folder](pc.md#the-project-folder).

```bat
py -3.12 -I tools\setup_pc.py --location "<project folder>\wsl\gow-decomp"
```

1. If `gow-decomp` is missing, setup verifies the [pinned Ubuntu WSL
   image](toolchain.md) and imports it as WSL 2. The location must be
   absent or empty. Use `--image FILE` for a local copy of the same image
   or `--distro NAME` to select a different dedicated project distro.
2. Setup checks the Ubuntu release, bootstraps Python if needed and runs
   `tools/setup_distro.py` as root under `tools/limit.sh`. It enables i386,
   installs missing apt packages and compilers, initialises Wine and installs
   the official and patched wibo, Codex and objdiff-cli.
3. It builds the splat venv in `/opt/venv`, prepares the [Codex home and
   deny list](subagents.md#setup-on-the-pc), then checks the compiler
   against the match records with Wine and both wibo builds. No disc is
   needed. Setup derives the project folder from `repo\` or
   `worktrees\<name>`. Give `--project-dir DIR` for another layout.
4. It creates the checkout's Windows `.venv` with the same hashed packages
   and sets the Git guard hook (`core.hooksPath` to `.githooks`).
5. The person signs Codex in with ChatGPT using the printed command and
   checks the [auto-mode entries](pc.md#auto-mode).

Run the same command again to install missing tools. An existing distro
needs no image or location. To check the pins and run all three match
checks without installing or changing settings, use

```bat
py -3.12 -I tools\setup_pc.py --check
```

Review reported version differences, extra venv packages and missing deny
entries. Setup installs only the apt packages that are missing, so a rerun
on a complete distro runs no apt command and upgrades nothing. It leaves a
venv using another Python and existing deny lists alone. A pending Codex sign-in counts separately
from setup failures.

## Extract and split

The disc image stays outside the checkout. `extract_disc.py` copies the boot
executable into the git-ignored `disc/` and refuses it unless its size and
SHA-1 match `config/executables.toml`:

```bat
py -3.12 -I tools\extract_disc.py "<disc image>" disc
```

Then split. Delete `asm\` first: splat leaves stale files behind.

```bat
rmdir /s /q asm
.venv\Scripts\python -m splat split config\SCUS_973.99.yaml
```

The distro venv can also split after clearing `asm/`. From the checkout
root in the distro, run

```sh
sh tools/limit.sh /opt/venv/bin/python -m splat split config/SCUS_973.99.yaml
```

Both venvs give the same split, except that on Windows splat writes
`asm/data/elf_header.s` and `asm/data/elf_trailer.s` with CRLF line endings.

This writes `asm/`, `assets/` and `SCUS_973.99.ld`, all git-ignored.
`asm/matchings/` holds the original's code of every decompiled function.
Only `make objdiff` assembles it. The reference map also reads it.
The link and match checks use the compiled object.
splat leaves `include/include_asm.h`, `macro.inc` and
`labels.inc` alone: they are tracked and ours.

## Map references

After splitting, run `sh tools/limit.sh python3 tools/refmap.py` in the
distro to write the [reference map](refmap.md) under `build/refmap/`.
After building, add `--objects` to compare targets with the compiled units.
After splitting, run `sh tools/limit.sh python3 tools/classes.py --check`
to verify the [class catalogue](classes.md) and write the class reports
under `build/classes/`. Both tools build the reference map in memory.

## Build and byte match

From the repository root:

```bat
wsl -d gow-decomp -- sh tools/limit.sh make
```

This assembles `asm/`, compiles `src/` with ee-gcc 2.95.3-136 under Wine,
links with the splat linker script and compares the result with
`disc/SCUS_973.99`. It prints `SCUS_973.99: OK (matches original)` when the
output is byte-identical.

Two build steps work around the mix of old and new tools:

- **SN objects and GNU ld.** SN's assembler writes a symbol table whose local
  count (`sh_info`) is too low, and GNU ld rejects it. Each compiled object is
  passed through `objcopy`, which rewrites the table and leaves code and
  relocations alone.
- **Section alignment.** GNU as gives every MIPS `.text` section 16-byte
  alignment; the game's functions are 8-aligned, so assembly objects are set
  back to 8.

## Build the objdiff project

After splitting, run `sh tools/limit.sh make objdiff` in the distro.
Run it again after moving the worktree or changing the split. It writes
the git-ignored `objdiff.json` with this worktree's Linux path and one
unit per source under `src/`. See [Diffing](matching.md#diffing) for the
Windows GUI and the command-line report.

- The bases are the ordinary `build/src/*.cpp.o` objects after `objcopy`.
- For each target, `tools/objdiff_config.py` checks the splat labels,
  addresses and sizes against `config/symbol_addrs.txt` and includes the
  files from `asm/matchings/<unit>/` in address order. It places their data
  at offsets relative to the unit's configured section starts. Make uses the same
  assembler flags and 8-byte alignment fix as for the link. The resulting
  `build/objdiff/target/<unit>.o` retains symbolic relocations.
- splat includes alignment padding in the function size. When an unlabelled
  alignment nop follows a return and its delay slot, the target symbol
  ends after the delay slot as it does in SN's object. The nop stays in
  `.text`.

## Adding a decompiled function

1. Write it under `src/` and get it to match, using
   `tools/compiler_id/run.py --diff` (copy it into `tools/compiler_id/cases/`
   with an `// @addr 0x... @size 0x...` header).
2. Add a `cpp` segment for it in `config/SCUS_973.99.yaml`, from the
   function's start to the next function's start, with `asm` segments on
   either side ([units.md](units.md)).
3. Inspect the object's allocated sections. For each nonempty `.rodata` or
   `.data`, split the assembly range around it and add a dotted entry
   with the `cpp` name. Include the zeros up to the next block. See
   [units.md](units.md#splat-segments).
4. Add its GCC 2.95 mangled name and address to `config/symbol_addrs.txt`.
   Put `type:func size:0x...` in the comment. Count bytes up to the next
   function start, including alignment padding.
5. Delete `asm/` and re-split. Regenerate the function and data records in
   the distro. Review every changed range under `config/functions/` and
   `config/data/`. Investigate any unexpected function boundaries before
   keeping the changes.

   ```sh
   sh tools/limit.sh python3 tools/hash_functions.py --write
   ```

6. Run the [match checks](matching.md) one at a time, then the byte match.

   ```sh
   sh tools/limit.sh python3 tools/hash_functions.py --check
   sh tools/limit.sh python3 tools/check_matches.py
   sh tools/limit.sh python3 tools/check_matches.py --disc
   sh tools/limit.sh make
   ```

7. Rewrite the [progress table](status.md#progress) and commit it with the
   function.

   ```sh
   sh tools/limit.sh python3 tools/check_matches.py --status write
   ```

## Traps

- **Lost function starts after a cut.** splat finds some function starts
  only from calls in the same segment. When a cut moves every caller of a
  function into another segment, splat merges that function into the bytes
  before it, and `hash_functions.py --check` reports the changed records.
  Pin the start in `config/symbol_addrs.txt` with a comment, re-split and
  check again; never regenerate the records to fit.
- **Assembler encodings.** Modern gas assembles `move` as `or`, where SN's
  assembler uses `daddu`, and encodes `break 7` differently. Assemble compiled
  code with SN's own assembler (`ee-gcc.exe -c` does).
- **Exception frames.** Without `-fno-exceptions`, every C++ object adds an
  unwind frame to `.data` and shifts it.
- **Wine keeps pipes open.** The first Wine client starts wineserver and the
  session's programs, which inherit its standard output and error and stay
  for about 90 seconds after the last client. A tool that reads a compiler's
  output through a pipe waits that long after every compile, so the tools
  collect it through files (`tools/proc.py`). Do the same in a new tool.
- **Wine paths.** Wine takes relative paths as given, so compile from the
  repository root.
- **WSL from Git Bash.** Set `MSYS_NO_PATHCONV=1`, or `/opt/...` paths get
  rewritten. Loop variables passed through `wsl ... bash -c "..."` get eaten;
  put the commands in a script file. `/tmp` in the distro does not survive
  between invocations. `pkill -f <pattern>` inside `bash -c` can match and
  kill its own shell.
- **splat gap.** splat shows the EE's `cvt.w.s` as a raw `.word`.
- **Hyphens.** ee-gcc under Wine has no problem with hyphens in paths, but
  keep worktree names hyphen-free anyway ([pc.md](pc.md)).
