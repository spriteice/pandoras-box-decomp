#!/usr/bin/env python3
"""Copy the boot executable off the disc image into disc/ and verify it.

    python tools/extract_disc.py "<iso>" disc
    python tools/extract_disc.py "<iso>" disc --list

SYSTEM.CNF names the boot executable. Each executable is checked against its
size and SHA-1 in config/executables.toml; a file that does not match is
deleted and the script fails. disc/ is git-ignored and never leaves the PC.
"""
import argparse
import hashlib
import os
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import iso9660  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXECUTABLES = os.path.join(ROOT, "config", "executables.toml")
BOOT_KEY = "BOOT2"


def boot_name(cnf):
    """The executable SYSTEM.CNF boots: BOOT2 = cdrom0:\\NAME;1 -> NAME."""
    for line in cnf.splitlines():
        key, _, value = line.partition("=")
        if key.strip().upper() == BOOT_KEY:
            return value.strip().split("\\")[-1].split(";")[0]
    raise SystemExit(f"SYSTEM.CNF has no {BOOT_KEY} line")


def load_expected(path=EXECUTABLES):
    with open(path, "rb") as f:
        return {e["name"]: e for e in tomllib.load(f)["executable"]}


def verify(name, data, expected):
    e = expected.get(name)
    if e is None:
        return f"{name}: not in config/executables.toml"
    if len(data) != e["size"] or hashlib.sha1(data).hexdigest() != e["sha1"]:
        return f"{name}: size or SHA-1 differs from config/executables.toml"
    return None


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("iso")
    ap.add_argument("outdir")
    ap.add_argument("--list", action="store_true", help="list the disc's files only")
    args = ap.parse_args(argv)

    with open(args.iso, "rb") as f:
        files = dict(iso9660.list_files(f))
        if args.list:
            for path, extents in files.items():
                print(f"{iso9660.file_size(extents):>12}  {path}")
            return 0
        cnf = iso9660.read_file(f, files["SYSTEM.CNF"]).decode("ascii", "replace")
        name = boot_name(cnf)
        data = iso9660.read_file(f, files[name])

    problem = verify(name, data, load_expected())
    if problem:
        sys.exit(problem)
    os.makedirs(args.outdir, exist_ok=True)
    with open(os.path.join(args.outdir, name), "wb") as out:
        out.write(data)
    print(f"{name}: OK ({len(data)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
