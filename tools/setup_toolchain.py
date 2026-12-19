#!/usr/bin/env python3
"""Install or check the pinned toolchain from config/toolchain.toml.

Run inside the gow-decomp WSL distro, from the repository root:

    wsl -d gow-decomp -u root -- python3 tools/setup_toolchain.py --install
    wsl -d gow-decomp -- python3 tools/setup_toolchain.py --check

--install downloads each compiler archive into the cache (or reuses a cached
copy), refuses any whose SHA-256 differs from the config, and unpacks it into
compiler_dir. --game-only installs only the game archive. --compiler-dir DIR
overrides the installation root and keeps the cache under it. --runner DIR
installs the pinned Win32 runner alone. --check verifies the game compiler's
files and the apt package versions. Only problems and totals are printed.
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
        url = entry.get("url") or f"{cfg['base_url']}/{entry['file']}"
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


def install_runner(cfg, directory):
    runner = cfg["runner"]
    name = runner["url"].rsplit("/", 1)[1]
    path = fetch({"cache_dir": directory}, dict(runner, file=name))
    os.chmod(path, 0o755)
    print(f"installed runner {path}")


def install(cfg, game_only=False):
    names = []
    for entry in cfg["archive"]:
        name = entry["file"].split(".tar.")[0]
        if game_only and name != cfg["game_compiler"]["name"]:
            continue
        archive = fetch(cfg, entry)
        dest = os.path.join(cfg["compiler_dir"], name)
        if os.path.exists(dest):
            shutil.rmtree(dest)
        os.makedirs(dest)
        unpack(archive, dest)
        names.append(name)
    if game_only and len(names) != 1:
        raise SystemExit("expected one game compiler archive")
    if not game_only and cfg["bundle"]["install"]:
        install_bundle(cfg)
        names.extend(cfg["bundle"]["install"])
    print(f"installed {len(names)} compilers into {cfg['compiler_dir']}")


def install_bundle(cfg):
    bundle = fetch(cfg, cfg["bundle"])
    for name in cfg["bundle"]["install"]:
        dest = os.path.join(cfg["compiler_dir"], name)
        if os.path.exists(dest):
            shutil.rmtree(dest)
        unpack(bundle, dest, members_under=name)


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


def refuse_upgrades(simulation):
    """apt-get --simulate lists a previous version in brackets for replacements.

    --no-upgrade on install protects only the packages explicitly requested.
    Dependencies may still require upgrades.
    """
    for line in simulation.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[0] == "Inst" and fields[2].startswith("["):
            raise ValueError(f"apt would replace installed {fields[1]} {fields[2]}")


def apt_versions(cfg):
    """Packages left in the dpkg database with only config files have a version too."""
    versions = {}
    for p in cfg.get("apt", []):
        name = p["package"]
        r = subprocess.run(["dpkg-query", "-W", "-f=${db:Status-Status} ${Version}", name],
                           capture_output=True, text=True)
        status, _, version = r.stdout.strip().partition(" ")
        if r.returncode not in (0, 1):
            raise ValueError(f"dpkg-query {name}: {r.stderr.strip()}")
        if not r.returncode and status == "installed" and version:
            versions[name] = version
    return versions


def check_apt(cfg, versions=None):
    if versions is None:
        versions = apt_versions(cfg)
    problems = []
    for p in cfg.get("apt", []):
        version = versions.get(p["package"])
        if not version:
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
    mode.add_argument("--game-only", action="store_true")
    mode.add_argument("--runner", metavar="DIR")
    ap.add_argument("--compiler-dir", metavar="DIR")
    args = ap.parse_args(argv)
    cfg = load()
    if args.runner:
        install_runner(cfg, args.runner)
        return 0
    if args.compiler_dir:
        cfg["compiler_dir"] = args.compiler_dir
        cfg["cache_dir"] = os.path.join(args.compiler_dir, "_dl")
    if args.install or args.game_only:
        install(cfg, args.game_only)
    problems = check_compiler(cfg) + (check_apt(cfg) if args.check else [])
    for p in problems:
        print(p)
    print(f"toolchain: {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
