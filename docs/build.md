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
   the official and patched wibo, Codex and objdiff-cli. It fetches the
   pinned m2c commit into `/opt/m2c/<commit>/` for [batch drafts](batch.md).
   `--check` verifies HEAD and checks for changed, extra or ignored files.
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

Make assembles the split and compiles `src/game.cpp` once for the link.
SN ee-gcc 2.95.3 build 136 sees all the included parts in order. The raw
object is `build/src/game.cpp.o`. `tools/unit_pieces.py --cut game` writes
one ELF object for each [source range](units.md#splat-segments). GNU ld
links them among the assembly ranges. Make compares the entire image with
`disc/SCUS_973.99` and prints `SCUS_973.99: OK (matches original)` on success.
It then runs the near-miss behaviour check.

- **SN objects and GNU ld.** SN's symbol table undercounts local symbols.
  The cutter writes fresh tables and leaves out debug and register metadata.
  A unit linked whole still goes through `objcopy` to fix its table.
- **Addresses the linker set.** `config/link_symbols.txt` gives ld the end of
  the program, the stack and a heap size of 0. Source refers to them by name,
  and no section holds them.
- **Section alignment.** GNU as gives `.text`, `.data` and `.bss` 16-byte alignment.
  Make resets `.text` to 8 for the game's functions and `.data` and `.bss`
  to 1. Each data range includes padding up to the next range. Extra
  alignment would move assembly that follows a compiled range.

## Build the objdiff project

After splitting, run `sh tools/limit.sh make objdiff` in the distro.
Run it again after moving the worktree or changing the split. It writes
the git-ignored `objdiff.json` with this worktree's Linux path and one
unit per compiled text range. See [Diffing](matching.md#diffing) for the
Windows GUI and the command-line report.

- The bases are the linker inputs. For game code these are
  `build/src/game/<address>.cpp.o`. objdiff reads the offset of a `%hi` only
  from the relocation listed right after it, so `tools/unit_pieces.py` lists
  the relocations in the order GNU as gives the target.
- For each target, `tools/objdiff_config.py` checks the splat labels,
  addresses and sizes against `config/symbol_addrs.txt` and includes the
  files from `asm/matchings/<piece>/` in address order. It places their data
  at offsets relative to the unit's configured section starts. Make uses the same
  assembler flags and 8-byte alignment fix as for the link. The resulting
  `build/objdiff/target/<piece>.o` retains symbolic relocations.
- splat includes alignment padding in the function size. When an unlabelled
  alignment nop follows a return and its delay slot, the target symbol
  ends after the delay slot as it does in SN's object. The nop stays in
  `.text`.

## Adding a decompiled function

1. Find its range and references with [the map](refmap.md). Add the
   compiler's mangled name and address to `config/symbol_addrs.txt`.
   Give it `type:func size:0x...` through the next start, including padding.
2. Write it in a part under `src/game/`. Add each new part to `src/game.cpp`
   once. Keep ordinary definitions in original address order. To try a
   function alone first, copy it to `tools/compiler_id/cases/` under an
   `// @addr 0x... @size 0x...` header and run `tools/compiler_id/run.py --diff`.
3. For a match, replace its assembly range with a `cpp` entry named
   `game/<address>`. Keep assembly on either side. Give each new data
   range a dotted entry with its own address. For local statics include
   any guard words. Use a `.bss` row with `vram` for uninitialised storage
   and a `.data` row for statics with explicit zero initialisers.
   Use eight upper-case hex digits in each piece name.
   See [splat segments](units.md#splat-segments).
   A class's first ordinary virtual also brings
   [its vtable](units.md#linking-a-vtable-from-source).
4. Delete `asm/` and [split again](#extract-and-split). Derive constant
   and local static addresses from the disc. If the tool reports a missing
   range, add the entry it prints, split again and rerun it.

   ```sh
   sh tools/limit.sh python3 tools/unit_pieces.py --write
   sh tools/limit.sh python3 tools/hash_functions.py --check
   ```

   Investigate changed boundaries. Only for intended changes, regenerate
   the hashes with `sh tools/limit.sh python3 tools/hash_functions.py --write`.
   Review the records in `config/constants.toml`, `config/functions/` and
   `config/data/`.
5. Update [progress](status.md#progress) and run the [merge checks](matching.md#before-a-merge).

   ```sh
   sh tools/limit.sh python3 tools/check_matches.py --status write
   sh tools/limit.sh python3 tools/check_all.py --draft
   ```

   Run the last command again without `--draft` after committing.

For a near miss, guard the function with `#ifdef NONMATCHING` and explain
the difference directly above the definition. Leave the range in `asm`.
The split already supplies it. Do not add `INCLUDE_ASM` or record new
constants for this compile. Check it with `--disc` and run `make`.

## Traps

- **Lost function starts after a cut.** splat finds some function starts
  only from calls in the same segment. When a cut moves every caller of a
  function into another segment, splat merges that function into the bytes
  before it, and `hash_functions.py --check` reports the changed records.
  Pin the start in `config/symbol_addrs.txt` with a comment, re-split and
  check again; never regenerate the records to fit.
- **Address pairs read as numbers.** splat takes a pair for a plain number when
  its value is 0 or lies outside every section and nothing names it. It can also
  leave a low half as a number when the high half was set far above, before a loop
  or a branch.
  `refmap.py --objects` then reports a relocation of ours that the split lacks.
  Once the bytes match, add the halves it missed to `config/reloc_addrs.txt` and split
  again. Do the same when the objdiff report scores a matched function below
  100% because the split names an address in another way.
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
