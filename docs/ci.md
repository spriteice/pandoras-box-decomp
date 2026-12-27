# CI

All CI runs on **GitHub-hosted runners**. Nothing runs on the PC as CI: there
are no self-hosted runners, because this repository is public and a
self-hosted runner would run code from any pull request on the person's PC.

The byte match needs the disc, so it runs on the PC by hand, before every
push of C++ or assembly ([matching.md](matching.md)), on at most two
processors. Local checks run one after another, never at the same time
(`tools/limit.sh` holds a lock). A PR merges only when both are green.

## Jobs (`.github/workflows/ci.yml`)

| Job | Runs on | Checks |
|---|---|---|
| `tested` | every push and PR | on a push to `main` only: whether the merge was already tested (below) |
| `guard` | every push and PR | `tools/check_repo.py` on the tree, and on every commit the push or PR adds (a new branch: every commit not yet on `main`): no file from the disc, no SDK or compiler file, no listing, no session link in a file or commit message |
| `pull-request-text` | PR opened, edited, reopened, synchronised | the PR body has no session link |
| `tools` | every push and PR | [Library config](libraries.md) checked without SDK or disc, `python -m unittest discover -s tests -t .` including `check_sources.py`, `check_decls.py`, `check_offsets.py` and `check_addresses.py` on the C++ tree |
| `matches` | every push and PR | installs MIPS binutils, pinned wibo and the game compiler and checks [function hashes](matching.md), near misses and warnings. Match totals go in the job summary, and the [progress table](status.md#progress) must be current. `check_behaviour.py --fixtures` compiles both versions of each behaviour fixture and checks its verdict without the disc. `check_layout.py` compiles field offsets to assembly and checks names and offset comments |

The `matches` job also runs `tools/unit_pieces.py --fixtures`. GNU ld links
a complete test unit and then a partial compile beside the missing ranges.
The images must agree. The fixture checks the shared string and inline
function addresses, drops an unused constructor that the partial compile
writes out, and requires a swapped source order to fail.

The partial compile omits a function with local statics. Make assembles the
missing `.data` and `.bss` ranges between compiled pieces. Both sections
must keep their addresses and sizes after relinking. The flat image alone
cannot show a change in `.bss`. A behaviour fixture exercises a local
static with its guard clear and set.

## Merges are not tested twice

A push to `main` is usually a squash merge of a PR whose branch CI has just
tested. `tested` runs `tools/ci_tested.py`, which asks GitHub for the PR
merged as the pushed commit and skips the jobs that check only the tree when
both hold:

- the PR's head commit has the same tree as the pushed commit (the branch was
  up to date with `main`, so the merge holds nothing CI has not seen), and
- this workflow's push run on that head commit succeeded.

Only a push run on the head counts, because it checked out exactly that tree;
a `pull_request` run tested GitHub's merge into the `main` of that moment.
When `tools` and `matches` skip the tree, `guard` still checks the new commit.
A squash merge's message is written at merge time. Any other push to `main`
or an error from the GitHub API runs every job (the API error as a warning).
This relies on `main` never being force-pushed.

## Safety

- The workflows need only `contents: read`; `tested` also reads Actions runs
  and pull requests. No job uploads artifacts or caches anything derived from
  the game.
- Fork pull requests run with GitHub's default restrictions (no secrets, a
  read-only token). The repository holds no secrets.
- `main` is never force-pushed.
