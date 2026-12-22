# Toolchain

Every tool is pinned, and nothing the tools are made of is ever committed.

| What | Where it comes from | Pinned by |
|---|---|---|
| Ubuntu 24.04.5 WSL 2 image | Ubuntu releases, amd64 | Image URL, SHA-256 and installed VERSION_ID in `config/toolchain.toml` |
| Codex CLI and code-mode host | OpenAI's Linux musl release | Both archive SHA-256 pins, CLI version and installed host SHA-256 in `config/toolchain.toml` |
| PS2 compilers (10 ee-gcc builds, 5 Metrowerks 3.0 builds) | [decompme/compilers](https://github.com/decompme/compilers) releases | SHA-256 of each archive in `config/toolchain.toml` |
| The game's compiler, ee-gcc 2.95.3-136 | the archive above | SHA-256 of `ee-gcc.exe`, `cc1plus.exe`, `cpp.exe` and `as.exe` in `config/toolchain.toml` |
| wibo 1.2.0 for CI | [decompals/wibo](https://github.com/decompals/wibo/releases) | URL and SHA-256 in `config/toolchain.toml` |
| GNU binutils for MIPS, make, Wine | Ubuntu 24.04 apt | package version prefix in `config/toolchain.toml` |
| splat, spimdisasm, rabbitizer and their dependencies | PyPI | SHA-256 of every file in `config/requirements.txt` |
| Distro `/opt/venv` and Windows `.venv` | Python 3.12 and PyPI | Python version in `config/toolchain.toml`, exact packages and hashes in `config/requirements.txt` |
| m2c (GPL-3.0) | [matt-kempster/m2c](https://github.com/matt-kempster/m2c) | No releases. Git URL, commit and installation directory in `config/toolchain.toml` |
| objdiff-cli | [encounter/objdiff releases](https://github.com/encounter/objdiff/releases) | Version, Linux URL, SHA-256 and install path in `config/toolchain.toml` |
| objdiff Windows GUI | Same release as objdiff-cli | 3.8.3, checked manually |

## objdiff

Use the Windows GUI and Linux x86-64 `objdiff-cli` from the same upstream
release, checked against the SHA-256 GitHub publishes. In the distro the
CLI goes in `/opt/objdiff/<version>/objdiff-cli` (`HANDOFF.md` on the PC
records the installed version and hash). Set `GOW_OBJDIFF_CLI` to that file
and `GOW_OBJDIFF_VERSION` to its version for the commands in these docs and
for subagent runs that use objdiff. Check the version with
`sh tools/limit.sh "$GOW_OBJDIFF_CLI" -V`. Only viewing a
diff or generating a [report](matching.md#diffing) needs objdiff.
`make objdiff` itself uses Python and the existing build tools.

## Compilers

`tools/setup_toolchain.py --install` (run as root in the `gow-decomp` distro)
downloads each archive into `/opt/compilers/_dl/`, refuses and deletes any
whose SHA-256 differs from the config, and unpacks each compiler into
`/opt/compilers/<name>/`. Builds that are published only inside the combined
`ps2_compilers.tar.xz` are taken from it. `--check` verifies the game
compiler's files and the apt package versions; the build should run it first.

- Linux builds (ee-gcc 2.9 and 2.96) are 32-bit and need `libc6:i386`.
- SN builds (ee-gcc 2.95.x) and Metrowerks builds are Windows programs run
  through Wine; the Wine prefix is `/opt/wineprefix`.
- Metrowerks 2.x and 3.0.1 builds need a FlexLM license, so they are left
  out, and the license check is not bypassed.
- The game's compiler is `/opt/compilers/ee-gcc2.95.3-136/bin/ee-gcc.exe`.
  Its bundled assembler is `as.exe` 2.9-ee-991111b; `Ps2EeAs.exe` 1.9.25 is
  in the same folder.

The SDK (Sony's libraries and headers, RenderWare) is never downloaded or
committed. Anything that needs it reads the person's own copy through an
environment variable, set on the PC only.

## Installing only what CI needs

`setup_toolchain.py --game-only` installs the game compiler alone and checks
its pinned files. `--compiler-dir DIR` sets the parent of the compiler
directories and puts the download cache in `DIR/_dl`. Set `GOW_COMPILER_DIR`
to that parent for `check_matches.py`.

`setup_toolchain.py --runner DIR` installs `DIR/wibo-x86_64` after checking
its SHA-256. Set `GOW_WIN32_RUNNER` to that file for the match check or the
build. Both default to Wine. CI runs wibo on Ubuntu without Wine or i386
packages.

## Updating a pin

Change a pin only with the reason in the commit message: download the new
archive, compute its SHA-256, update `config/toolchain.toml`, and run
`setup_toolchain.py --install` and the byte match. Python pins are compiled
from `config/requirements.in` with the `uv` command at the top of that file.
