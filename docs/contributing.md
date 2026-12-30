# Contributing: the rules for every change

Rules marked **(checked)** are enforced by `tools/check_repo.py` (in CI and
the pre-push hook), the match checks or the tests under `tests/`.

## Priorities

- Game code: matching the original bytes first, readability second. Never
  hand-optimise.
- Tools, tests and CI: robust first, then focused, then clean. No sleeps or
  retry loops.
- Fix the root cause in the right place. If that is bigger than the current
  item, propose it as a new item instead of widening the change.
- A green check proves only what it checks.

## Never in the repo, CI, PRs or GitHub comments

This repository is public. Nothing below may reach it, in any commit, ever.

- Any file from any release or disc image of the game: the executable, IOP
  modules, `PART1.PAK`, `GODOFWAR.TOC`, extracted assets, audio, textures,
  models. **(checked** by folder, extension, binary content, size, and the
  SHA-1 of every file on the disc in `config/disc_files.toml`, in every pushed
  commit**)**
- Any SDK, compiler or middleware file, including headers, libraries,
  manuals and the RenderWare SDK. **(checked** by file name, extension and
  copyright text**)**
- Disassembly or listings generated from the original executable. They stay
  in the git-ignored `asm/` and `build/`. **(checked** by the splat comment
  format and by counting raw data directives**)**
- Screenshots and recordings of the game. They go in the project folder's
  `reference\`, outside the checkout.
- Links to a single Claude session. Tooling adds one to PR footers and commit
  trailers, so re-read a PR body after every open or edit. **(checked** in
  files, commit messages and PR bodies**)**
- Plan item numbers, because the plan is private. Say what is pending in
  words; linking an item's issue (`#n`) is fine.
- Personal details of the person: names, e-mail addresses, paths on their PC.
- A README file, anywhere and under any extension. Everything is recorded
  under `docs/`, starting at [index.md](index.md). **(checked)**
- Allowed: source we write that rebuilds the original, including decompiled
  data tables and strings. Large embedded assets are read from the person's
  disc at build time, from byte ranges listed in config.
- Publishing anywhere outside GitHub, such as a decomp.me scratch, needs the
  person's okay each time.

Enable the pre-push hook in every clone and worktree:

```sh
git config core.hooksPath .githooks
```

## Matching

- A function is done only when it matches byte for byte. Equivalent code that
  does not match is never marked matched.
- Every function the normal build compiles must match. A near miss stays
  behind `#ifdef NONMATCHING` and keeps its `asm` range in the split. The game
  unit needs no `INCLUDE_ASM`.
- A near miss does what the original does, bugs included, with a comment
  directly above saying how its code differs (registers, stack slots, order,
  size, branch-target padding). **(checked)** `tools/check_sources.py` looks
  for `original`, `compiler`, `ee-gcc` or a word beginning with `differ` in
  adjacent comment lines above a function in or containing a branch selected
  by `NONMATCHING`. Only the tools define that macro. Use `#ifdef`, `#ifndef`
  or a direct `defined` test, optionally negated with `!`. Review checks the
  explanation. **(checked)** After the byte match, `make` runs
  [each near miss beside the original](matching.md#near-miss-behaviour-check)
  in the R5900 interpreter. Observable events must agree and the inputs must
  cover both functions.
- Code that matches but cannot be what the developers wrote carries
  `// FAKEMATCH: <reason>` directly above the definition. **(checked)**
  `tools/check_sources.py` refuses an empty reason, a misplaced marker or
  one on a near miss. [Progress](status.md#progress) counts each marked
  definition once.
- A compiled function that the finished game does not hold is listed in
  `config/units.toml` with a `why`, and nothing in the object may refer to it.
  Never list one because its address is unknown.
  **(checked** as described in [units.md](units.md#dropped-functions)**)**
- Compiler warnings fail the build unless `config/compiler_warnings.toml`
  allows them, each with a `why`. Unused entries fail too. **(checked** by
  `tools/check_matches.py`**)**
- Inline assembly and `register` only for an instruction C++ cannot express
  (EE-only instructions such as `mult` with three operands, `lq`/`sq`, COP0
  and COP2 access) or a function the original wrote in assembly. Those in the
  game are rewritten as inline assembly with our own names and comments, as
  spriteice chose on 2026-12-24. The startup object and the libraries stay in
  the local split. Never use it to coax the compiler. Each use is listed in `config/inline_asm.toml` with a
  `why`. **(checked)** `tools/check_sources.py` checks tokens, including in
  macros. Each `[[allow]]` table names the repository-relative `file`, the
  qualified `function` (or `scope = "file"` for uses outside functions),
  `uses = ["asm"]`, `["register"]` or both in one array, and a nonempty
  `why`. Duplicate and unused permissions fail.
- Run the [match checks](matching.md) and the byte match on the PC before
  pushing C++ or assembly. Regenerate the records from the disc when a
  function boundary changes. Never edit a record by hand. **(checked** by CI
  against the recorded hashes and by the PC against the disc**)**
- Game code is built with SN ee-gcc 2.95.3 build 136,
  `-Os -G0 -fno-exceptions -g -fno-rtti -fstrict-aliasing -mvu0-use-vf0-vf31`
  ([compiler survey](compiler-survey.md), [approved flags](units.md#vtables)). `-Wa,-L` keeps local labels. Any
  other compiler or flag for a unit is chosen by the written rule from a
  survey of that unit, and an exception names the person's approval.

## Names, constants, addresses

- Addresses and symbol names live in `config/`, never in tools or C++. A
  symbol keeps its placeholder name (`func_<addr>`, `D_<addr>`, `B_<addr>`)
  until understood, and is renamed in `config/symbol_addrs.txt`.
  **(checked** for tools by `tests/test_repo_rules.py`**)**
- A function defined in `src/` is named in `config/symbol_addrs.txt` by its
  GCC 2.95 mangled name (`FindData__10wadContextPCcPi`), or the link fails.
  `mips-linux-gnu-nm` on the object shows it.
- Use the symbol for every program address in C++, even where a number
  would match. **(checked)** In CI, `tools/check_addresses.py` checks integer
  literals and literal expressions using `+`, `-` or `|` in code and macros.
  It covers recorded function starts and every byte from the start of
  `.data` through the last byte of `.bss`. Other text addresses and values
  computed through variables need review. On the PC, `refmap.py --objects`
  lists every missing relocation in matched functions.
- In tools and config, every constant gets a name. In decompiled code, name a
  constant once its meaning is known; an unknown literal stays a literal.
- Unknown struct fields are `unk<OFFSET>` and padding is `pad<OFFSET>`,
  offsets in upper-case hex. **(checked)** `tools/check_decls.py` checks
  names and `tools/check_layout.py` checks offsets.
- A bit-field has no address, so `tools/check_layout.py` refuses an offset in
  its name or comment. Give the offset of the word that holds it. Unknown ones
  are `bits<N>`, N the number of the first bit in decimal.
- Use fields for fixed offsets. Never access padding. **(checked)**
  `tools/check_offsets.py` checks both sides of guards and macro bodies.
  It checks constant steps and indices through casts to pointers other
  than known class or struct pointers. It also checks displacements inside
  any pointer cast, except whole objects stepped over through a locally
  declared class or struct pointer. A variable offset may have a negative
  adjustment. Constants include integer literals, `sizeof`, enumerators,
  file-scope integer constants, constant macros and a macro's own parameters.
  A displacement moved into a local variable first needs review.
- Each exception in `config/offset_casts.toml` or `config/address_numbers.toml`
  needs a `[[allow]]` row with `file`, `function` (or `scope = "file"`), the
  printed `cast` or integer `value`, and a `why`. Duplicate and unused rows fail.
- There is one build (NTSC-U). If a PAL or NTSC-J build is added later, one
  source serves them all and each difference is tested by a named macro,
  never by which executable is being built.

## Types and declarations (one definition, one header)

- A class, struct, function or global used by more than one file has exactly
  one declaration in a header under `include/game/`, and every file, the
  defining one too, includes it. Never copy a type to read a few fields.
  **(checked)** `tools/check_decls.py` checks unique type definitions,
  placement of types named by another file, duplicate prototypes and
  `extern` declarations, and the header included by a function definition.
  It follows quoted includes beside the file and under `include/`. There are
  no SDK or system headers. Keep prototypes and `extern` declarations in
  the owning header (`include/game/unknown.h` for unplaced functions).
  A source may forward-declare a function it defines.
- Prototypes list parameters. In C++, `()` already means no parameters;
  `extern "C"` functions from C units use `(void)`.
- A type whose first bytes are not understood lives in a header, never in a
  source file, so the next reader of that object finds it. **(checked)**
  `tools/check_decls.py` requires types with unknown fields, padding or
  field offset comments to be in headers under `include/game/`.
- Classes follow the GCC 2.x layout the game uses: GCC 2.95 places the vtable
  pointer after the data members of the class that introduces virtual
  functions (so not always at offset 0), and vtable entries are
  `{short delta, short index, void *pfn}`. Declare members in the order that
  reproduces the original offsets. Never pad around a guessed vtable pointer.
  **(checked)** `tools/check_layout.py` measures class and struct offsets
  with the game compiler. It compares each `unk` or `pad` name and each
  trailing comment starting with an offset (for example `// 0x4C`) to the
  measured value.

## Shortcuts review refuses, however green CI is

- **Steering a match:** byte-offset casts instead of fields, wrapper macros
  that only change the code, dummy variables, dead stores, `volatile` or
  `register` added to move registers, inline assembly.
- **Changing behaviour:** a near miss that tests in another order, reads more
  or less, or fixes the bug.
- **Special cases in a tool:** code that picks out one function, unit, address
  or input. What one function needs goes in `config/` with a `why`.
- **Excusing instead of fixing:** an allow-list entry added because a check
  fails, not because the original shows it is so.
- **Checking with the wrong thing:** a survey run with another compiler,
  option set or executable than the claim is about.
- **A tool change without a test** that fails without it.
- **Weakening a check:** loosening, skipping or deleting a test, widening a
  tolerance, swallowing an error.
- **Patching the symptom:** editing generated output or a match record by
  hand.
- **Claiming more than was checked** in a PR or issue comment.

## Branches and PRs

- Work on `claude/<topic>` branches of this repository, never `main`, never a
  fork. PRs are squash-merged. A thread merges its own PR once CI is green on
  its head and the PC's byte match passes; it does not wait for the person.
- A thread watches its own CI (`gh run watch <run id> --exit-status`, output
  to a file) and never hands that to the person. It fixes a CI failure
  itself, and raises it only when it cannot.
- GitHub deletes a branch on merge. If a branch never merges, tell the person
  its name. Never delete a branch whose PR is open.
- Commit messages and PR bodies carry no session links (see above). The
  project-thread link in a PR's attribution header is allowed.
