#!/usr/bin/env python3
"""Hash every file on the disc image, or check the image against the hashes.

    python tools/hash_disc.py "<iso>" --write config/disc_files.toml
    python tools/hash_disc.py "<iso>" --check config/disc_files.toml

The config lists each file's path, size and SHA-1. tools/check_repo.py refuses
any committed file whose SHA-1 is in it, so no file from the disc can reach the
repository even under another name. Only problems and totals are printed.
"""
import argparse
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso9660  # noqa: E402

HEADER = """\
# Every file on the God of War (USA) disc, SCUS-97399: path, size and SHA-1.
# Written by tools/hash_disc.py from a verified dump; never edit by hand.
# tools/check_repo.py refuses any committed file whose SHA-1 is listed here.
"""


def hash_image(path):
    out = []
    with open(path, "rb") as f:
        for name, extents in iso9660.list_files(f):
            h = hashlib.sha1()
            for chunk in iso9660.read_chunks(f, extents):
                h.update(chunk)
            out.append({"path": name, "size": iso9660.file_size(extents), "sha1": h.hexdigest()})
    return out


def render(files):
    lines = [HEADER]
    for e in files:
        lines.append("[[file]]")
        lines.append(f'path = "{e["path"]}"')
        lines.append(f"size = {e['size']}")
        lines.append(f'sha1 = "{e["sha1"]}"')
        lines.append("")
    return "\n".join(lines)


def load(path):
    import tomllib  # Python 3.11+; --write works on older Pythons too

    with open(path, "rb") as f:
        return tomllib.load(f).get("file", [])


def compare(expected, actual):
    """Return a list of problems, empty when the two lists agree."""
    problems = []
    want = {e["path"]: e for e in expected}
    have = {e["path"]: e for e in actual}
    for p in sorted(want.keys() - have.keys()):
        problems.append(f"missing from image: {p}")
    for p in sorted(have.keys() - want.keys()):
        problems.append(f"not in config: {p}")
    for p in sorted(want.keys() & have.keys()):
        if (want[p]["size"], want[p]["sha1"]) != (have[p]["size"], have[p]["sha1"]):
            problems.append(f"differs: {p}")
    return problems


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("iso")
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", metavar="TOML")
    mode.add_argument("--check", metavar="TOML")
    args = ap.parse_args(argv)

    files = hash_image(args.iso)
    if args.write:
        with open(args.write, "w", encoding="utf-8", newline="\n") as f:
            f.write(render(files))
        print(f"wrote {len(files)} files to {args.write}")
        return 0
    problems = compare(load(args.check), files)
    for p in problems:
        print(p)
    print(f"{len(files)} files, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
