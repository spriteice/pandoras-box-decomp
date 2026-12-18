#!/usr/bin/env python3
"""Refuse game data, SDK or compiler files, listings and session links.

    python tools/check_repo.py                    # every tracked file
    python tools/check_repo.py --commits A..B     # every file and message in A..B
    python tools/check_repo.py --pre-push REMOTE  # from .githooks/pre-push (refs on stdin)
    python tools/check_repo.py --text FILE        # a PR body or comment ('-' for stdin)

The rules are in config/guard.toml; config/disc_files.toml and
config/executables.toml add the SHA-1 of every file on the disc. Only
problems and a total are printed. Exit status 1 means something was refused.
"""
import argparse
import fnmatch
import hashlib
import os
import re
import sys
import tomllib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gitenv  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ZERO_SHA = "0" * 40
GUARD = "config/guard.toml"
HASH_CONFIGS = (("config/disc_files.toml", "file"), ("config/executables.toml", "executable"))


class Rules:
    def __init__(self, guard, banned_sha1):
        self.session_links = [re.compile(p) for p in guard["session_link_patterns"]]
        self.max_bytes = guard["max_file_bytes"]
        self.dirs = guard["forbidden_dirs"]
        self.extensions = {e.lower() for e in guard["forbidden_extensions"]}
        self.names = {n.lower() for n in guard["forbidden_names"]}
        self.name_globs = [g.lower() for g in guard["forbidden_name_globs"]]
        self.text = [re.compile(p) for p in guard["forbidden_text_patterns"]]
        self.listing = [re.compile(p) for p in guard["listing_patterns"]]
        self.directive = re.compile(guard["data_directive_pattern"], re.M)
        self.directive_limit = guard["data_directive_limit"]
        self.allow = [(a["path"], a["rule"]) for a in guard.get("allow", [])]
        self.banned_sha1 = banned_sha1

    @classmethod
    def load(cls, root):
        def read(rel):
            with open(os.path.join(root, rel), "rb") as f:
                return tomllib.load(f)

        banned = {}
        for rel, key in HASH_CONFIGS:
            if os.path.exists(os.path.join(root, rel)):
                for e in read(rel).get(key, []):
                    banned[e["sha1"].lower()] = e.get("path") or e.get("name")
        return cls(read(GUARD), banned)

    def allowed(self, path, rule):
        return any(fnmatch.fnmatchcase(path, p) and r == rule for p, r in self.allow)

    def check_text(self, where, text):
        problems = []
        for pat in self.session_links:
            if pat.search(text):
                problems.append(f"{where}: Claude session link")
        return problems

    def check_file(self, path, data):
        """Return the problems with committing `data` at `path`."""
        problems = []

        def refuse(rule, why):
            if not self.allowed(path, rule):
                problems.append(f"{path}: {why}")

        low = path.lower()
        base = low.rsplit("/", 1)[-1]
        for d in self.dirs:
            if low.startswith(d.lower()) or f"/{d.lower()}" in f"/{low}":
                refuse("forbidden_dirs", f"inside {d}")
                break
        ext = os.path.splitext(base)[1]
        if ext in self.extensions:
            refuse("forbidden_extensions", f"{ext} file")
        if base in self.names:
            refuse("forbidden_names", "SDK, compiler or middleware file name")
        if any(fnmatch.fnmatchcase(base, g) for g in self.name_globs):
            refuse("forbidden_name_globs", "file name the project refuses (no README)")
        if len(data) > self.max_bytes:
            refuse("max_file_bytes", f"{len(data)} bytes, over {self.max_bytes}")
        sha1 = hashlib.sha1(data).hexdigest()
        if sha1 in self.banned_sha1:
            problems.append(f"{path}: same bytes as {self.banned_sha1[sha1]} on the disc")
        if b"\0" in data:
            refuse("binary", "binary content")
            return problems
        try:
            text = data.decode("utf-8")
        except UnicodeDecodeError:
            refuse("binary", "not UTF-8 text")
            return problems
        problems += self.check_text(path, text)
        if any(p.search(text) for p in self.text):
            refuse("forbidden_text_patterns", "SDK, compiler or middleware copyright text")
        if any(p.search(text) for p in self.listing):
            refuse("listing_patterns", "disassembly listing")
        n = len(self.directive.findall(text))
        if n >= self.directive_limit:
            refuse("data_directive_limit", f"{n} raw data directives")
        return problems


def git(*args, root=ROOT, data=None):
    r = gitenv.run(args, root, capture_output=True, input=data)
    if r.returncode:
        sys.exit(f"git {' '.join(args)}: {r.stderr.decode(errors='replace').strip()}")
    return r.stdout


def check_tree(rules, root=ROOT):
    problems = []
    for path in git("ls-files", "-z", root=root).decode().split("\0"):
        if not path:
            continue
        full = os.path.join(root, path)
        if os.path.islink(full) or not os.path.isfile(full):
            continue
        with open(full, "rb") as f:
            problems += rules.check_file(path, f.read())
    return problems


def check_commits(rules, revs, root=ROOT):
    """Check every commit `git rev-list <revs>` names: message and changed files."""
    problems = []
    commits = git("rev-list", *revs, root=root).decode().split()
    for c in commits:
        msg = git("log", "-1", "--format=%B", c, root=root).decode(errors="replace")
        problems += rules.check_text(f"commit {c[:10]} message", msg)
        out = git("diff-tree", "-r", "-z", "--root", "--no-commit-id", "--no-renames",
                  "--diff-filter=AM", c, root=root).decode()
        fields = out.split("\0")
        for meta, path in zip(fields[0::2], fields[1::2]):
            parts = meta.split()
            if len(parts) < 4 or parts[1] == "120000" or parts[1] == "160000":
                continue  # symlink or submodule: no file content
            blob = parts[3]
            data = git("cat-file", "blob", blob, root=root)
            problems += [f"commit {c[:10]}: {p}" for p in rules.check_file(path, data)]
    return problems, len(commits)


def pre_push_revs(lines):
    """Turn pre-push stdin lines into rev-list arguments, one list per ref."""
    out = []
    for line in lines:
        parts = line.split()
        if len(parts) != 4:
            continue
        _, local_sha, _, remote_sha = parts
        if local_sha == ZERO_SHA:
            continue  # deleting a remote branch pushes no content
        if remote_sha == ZERO_SHA:
            out.append([local_sha, "--not", "--remotes"])
        else:
            out.append([f"{remote_sha}..{local_sha}"])
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--commits", metavar="RANGE", help="rev-list range, e.g. origin/main..HEAD")
    mode.add_argument("--pre-push", metavar="REMOTE", help="run as the pre-push hook")
    mode.add_argument("--text", metavar="FILE", help="check text such as a PR body")
    ap.add_argument("hook_url", nargs="?", help=argparse.SUPPRESS)
    args = ap.parse_args(argv)

    rules = Rules.load(ROOT)
    if args.text:
        text = sys.stdin.read() if args.text == "-" else open(args.text, encoding="utf-8").read()
        problems = rules.check_text("text", text)
        what = "text"
    elif args.commits:
        problems, n = check_commits(rules, [args.commits])
        what = f"{n} commits"
    elif args.pre_push:
        problems, n = [], 0
        for revs in pre_push_revs(sys.stdin.read().splitlines()):
            p, k = check_commits(rules, revs)
            problems += p
            n += k
        what = f"{n} commits to push"
    else:
        problems = check_tree(rules)
        what = "tracked files"
    for p in problems:
        print(p)
    print(f"check_repo: {what}, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
