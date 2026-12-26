# The target

God of War (2005, PS2), NTSC-U, `SCUS-97399`, from the person's own disc.
Nobody else is doing a matching decompilation; existing work is static
recompilation PC ports built on PS2Recomp and mogaika's asset tools.

## The disc

15 files, listed with size and SHA-1 in `config/disc_files.toml` (written by
`tools/hash_disc.py`, which `tools/check_repo.py` uses to refuse any of them):
`SYSTEM.CNF`, `SCUS_973.99`, the IOP modules (`IOPRP300.IMG`, `SIO2MAN`,
`DBCMAN`, `SIO2D`, `MC2_S1`, `DS1O_S1`, `MC2_D`, `DS2U_D`, `LIBSD`, `989NOMID`,
`SMPD_IOP`), `GODOFWAR.TOC` and `PART1.PAK` (4.26 GB).

## The executable

| | |
|---|---|
| File | `SCUS_973.99`, 1,911,580 bytes |
| SHA-1 | `64b10db280304115da4bc2066238d29023df0a06` (also in `config/executables.toml`) |
| Entry | `0x00100008` |
| `.text` | `0x00100000`–`0x0029BBA4` (1.61 MB, 6,839 functions as split) |
| `.data` | `0x0029BC00`, size `0x15700` |
| `.rodata` | `0x002B1300`, size `0x15D18`; holds the GCC 2.x vtables |
| `.bss` | `0x002C7080`, size `0x95128` |
| `$gp` | `0x002CF070` (from `.reginfo`; the code makes no `$gp`-relative accesses) |
| Symbols | none: no `.symtab`, `.mdebug` or `.comment` |
| Startup object | `0x100000` to `0x100200` exclusive (4 functions) |
| Game code | `0x100200` to `0x26B6D0` exclusive (5,935 functions), [one translation unit](units.md#the-game-is-one-translation-unit) |
| Libraries | from `0x26B6D0` through the end of `.text` (900 functions), starting with 989snd |
| Language | C++ (GCC 2.x vtables, templates) |
| Builds | one executable, one region |

24 `.DVP.overlay.*` sections hold VU1 microcode. They are not loaded as EE
code and are kept as an opaque trailer for now.

The SDK libraries linked in are version 3.0 (`libkernl`, `libcdvd`, `libdma`,
`libgraph`, `libipu`, `libpad2`, `libdbc`, `libscf` at `3000`, `libmc2` at
`3010`), plus the EE side of 989snd.
