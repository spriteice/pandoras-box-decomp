#!/usr/bin/env python3
"""Install or check the pinned toolchain from config/toolchain.toml.

Run inside the gow-decomp WSL distro, from the repository root:

    wsl -d gow-decomp -u root -- python3 tools/setup_toolchain.py --install
    wsl -d gow-decomp -- python3 tools/setup_toolchain.py --check

--install downloads each compiler archive into the cache (or reuses a cached
copy), refuses any whose SHA-256 differs from the config, and unpacks it into
compiler_dir. --check verifies the game compiler's files and the apt package
versions. Only problems and totals are printed.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tomllib
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONFIG = os.path.join(ROOT, "config", "toolchain.toml")
CHUNK = 1 << 20


def load(path=CONFIG):
    with open(path, "rb") as f:
        return tomllib.load(f)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(CHUNK):
            h.update(chunk)
    return h.hexdigest()


def fetch(cfg, entry):
    """Return the path of a cached archive whose SHA-256 matches the config."""
    os.makedirs(cfg["cache_dir"], exist_ok=True)
    path = os.path.join(cfg["cache_dir"], entry["file"])
    if not os.path.exists(path):
        url = f"{cfg['base_url']}/{entry['file']}"
        with urllib.request.urlopen(url) as r, open(path + ".part", "wb") as out:
            shutil.copyfileobj(r, out)
        os.replace(path + ".part", path)
    got = sha256_file(path)
    if got != entry["sha256"]:
        os.remove(path)
        raise SystemExit(f"{entry['file']}: SHA-256 {got} differs from config; removed")
    return path


def unpack(archive, dest, members_under=None):
    """Unpack `archive` into `dest`, or only the top-level folder `members_under`."""
    with tarfile.open(archive) as t:
        if members_under is None:
            t.extractall(dest, filter="data")
            return
        prefix = members_under.rstrip("/") + "/"
        with tempfile.TemporaryDirectory(dir=os.path.dirname(dest)) as tmp:
            members = [m for m in t.getmembers() if m.name.startswith(prefix)]
            t.extractall(tmp, members=members, filter="data")
            shutil.move(os.path.join(tmp, members_under), dest)


def install(cfg):
    names = []
    for entry in cfg["archive"]:
        name = entry["file"].split(".tar.")[0]
        dest = os.path.join(cfg["compiler_dir"], name)
        shutil.rmtree(dest, ignore_errors=True)
        os.makedirs(dest)
        unpack(fetch(cfg, entry), dest)
        names.append(name)
    bundle = fetch(cfg, cfg["bundle"])
    for name in cfg["bundle"]["install"]:
        dest = os.path.join(cfg["compiler_dir"], name)
        shutil.rmtree(dest, ignore_errors=True)
        unpack(bundle, dest, members_under=name)
        names.append(name)
    print(f"installed {len(names)} compilers into {cfg['compiler_dir']}")


def check_compiler(cfg):
    gc = cfg["game_compiler"]
    base = os.path.join(cfg["compiler_dir"], gc["name"])
    problems = []
    for f in gc["files"]:
        path = os.path.join(base, f["path"])
        if not os.path.exists(path):
            problems.append(f"{gc['name']}/{f['path']}: missing")
        elif sha256_file(path) != f["sha256"]:
            problems.append(f"{gc['name']}/{f['path']}: SHA-256 differs from config")
    return problems


def check_apt(cfg):
    problems = []
    for p in cfg.get("apt", []):
        r = subprocess.run(["dpkg-query", "-W", "-f=${Version}", p["package"]],
                           capture_output=True, text=True)
        version = r.stdout.strip()
        if r.returncode or not version:
            problems.append(f"{p['package']}: not installed")
        elif not version_matches(version, p.get("version_prefix")):
            problems.append(f"{p['package']}: {version}, config wants {p['version_prefix']}")
    return problems


def version_matches(version, prefix):
    """Debian version '2.42-4ubuntu2' against prefix '2.42'; epochs are ignored."""
    if not prefix:
        return True
    upstream = version.split(":", 1)[-1]
    return upstream == prefix or upstream.startswith(prefix + ".") or \
        upstream.startswith(prefix + "-") or upstream.startswith(prefix + "~") or \
        upstream.startswith(prefix + "+")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--install", action="store_true")
    mode.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)
    cfg = load()
    if args.install:
        install(cfg)
    problems = check_compiler(cfg) + (check_apt(cfg) if args.check else [])
    for p in problems:
        print(p)
    print(f"toolchain: {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
