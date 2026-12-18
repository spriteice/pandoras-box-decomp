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
| `guard` | every push and PR | `tools/check_repo.py` on the tree, and on every commit the push or PR adds: no file from the disc, no SDK or compiler file, no listing, no session link in a file or commit message |
| `pull-request-text` | PR opened, edited, reopened, synchronised | the PR body has no session link |
| `tools` | every push and PR | `python -m unittest discover -s tests` |

Planned, once match records exist: a `matches` job that installs the pinned
compilers and Wine, compiles `src/`, and checks every record.

## Safety

- The workflows need only `contents: read`. No job uploads artifacts or
  caches anything derived from the game.
- Fork pull requests run with GitHub's default restrictions (no secrets, a
  read-only token). The repository holds no secrets.
- `main` is never force-pushed.
