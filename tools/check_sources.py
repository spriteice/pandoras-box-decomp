#!/usr/bin/env python3
"""Check near-miss comments and the exact scope of assembly exceptions."""
from dataclasses import dataclass
from pathlib import Path
import re
import sys
import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cxx_scan

NAME = re.compile(r"\bNONMATCHING\b")
DEFINED = re.compile(r"\bdefined\s*(?:\(\s*NONMATCHING\s*\)|\s+NONMATCHING\b)")
DIFFERENCE = re.compile(r"\b(?:original|compiler|ee-gcc|differ\w*)\b", re.I)
USES = re.compile(r"\b(asm|__asm|__asm__|register)\b")
ALLOW = cxx_scan.ROOT / "config/inline_asm.toml"


def polarity(file, directive):
    """Return +1 for a positive test, -1 for negative, 0 for unrelated."""
    key, args = directive.keyword, directive.args
    if not NAME.search(args):
        return 0
    if key in ("ifdef", "ifndef") and args == "NONMATCHING":
        return 1 if key == "ifdef" else -1
    if key not in ("if", "elif"):
        file.fail(directive.start, "unsupported NONMATCHING directive")
    tests = set()
    groups = []
    # Only a direct ! may invert a test. Check the operators around each
    # enclosing group as well, e.g. !(A && defined(...)) or (defined(...)) == 0.
    expr = DEFINED.sub("@", args)
    if NAME.search(expr) or "@" in args:
        file.fail(directive.start, "use defined(NONMATCHING)")
    tokens = re.findall(r"\w+|&&|\|\||\S", expr)

    def operand(first, last):
        if ((first and tokens[first - 1] not in ("(", "&&", "||"))
                or (last + 1 < len(tokens) and tokens[last + 1] not in (")", "&&", "||"))):
            file.fail(directive.start, "unsupported NONMATCHING expression")

    for i, token in enumerate(tokens):
        prev = tokens[i - 1] if i else ""
        if token == "(":
            groups.append(i)
        elif token == ")":
            if not groups:
                file.fail(directive.start, "unbalanced NONMATCHING condition")
            opening = groups.pop()
            if "@" in tokens[opening:i]:
                operand(opening, i)
        elif token == "@":
            operand(i - 1 if prev == "!" else i, i)
            tests.add(-1 if prev == "!" else 1)
    if groups:
        file.fail(directive.start, "unbalanced NONMATCHING condition")
    if len(tests) != 1:
        file.fail(directive.start, "mixed NONMATCHING tests")
    return tests.pop()


@dataclass
class Branch:
    start: int
    selected: bool
    negative: bool
    otherwise: bool = False


def near_ranges(file):
    stack = []
    for d in file.directives:
        key = d.keyword
        if key in ("define", "undef") and NAME.search(d.args):
            file.fail(d.start, "only the tools define NONMATCHING, test it directly")
        if key in ("if", "ifdef", "ifndef"):
            test = polarity(file, d)
            stack.append(Branch(d.start, test > 0, test < 0))
        elif key in ("elif", "else", "endif"):
            if not stack or (stack[-1].otherwise and key != "endif"):
                file.fail(d.start, f"unexpected #{key}")
            branch = stack.pop()
            if branch.selected:
                yield branch.start, d.start
            if key != "endif":
                test = polarity(file, d)
                stack.append(Branch(d.start, branch.negative or test > 0,
                                    branch.negative or test < 0, key == "else"))
    if stack:
        file.fail(stack[-1].start, "missing #endif")


def permissions(entries):
    allowed = set()
    if not isinstance(entries, list):
        raise ValueError("inline_asm.toml: expected [[allow]]")
    for index, row in enumerate(entries, 1):
        error = f"inline_asm.toml: invalid or duplicate allow entry {index}"
        if not isinstance(row, dict):
            raise ValueError(error)
        scope = "scope" if "scope" in row else "function"
        if (set(row) != {"file", "uses", "why", scope}
                or not all(isinstance(row[k], str) and row[k].strip() for k in ("file", "why", scope))
                or (scope == "scope" and row[scope] != "file")
                or not isinstance(row["uses"], list) or not row["uses"]):
            raise ValueError(error)
        for use in row["uses"]:
            if use not in ("asm", "register"):
                raise ValueError(error)
            key = row["file"], row.get("function"), use
            if key in allowed:
                raise ValueError(error)
            allowed.add(key)
    return allowed


def check(files, entries):
    allowed = permissions(entries)
    used = set()
    problems = []
    for file in files:
        ranges = list(near_ranges(file))
        for f in file.functions:
            if any(f.start < end and f.end > start for start, end in ranges):
                if not DIFFERENCE.search(file.comment_above(f.start)):
                    problems.append(f"{file.path}:{file.line(f.start)}: {f.name}: "
                                    "describe the near-miss difference directly above the definition")
        for m in USES.finditer(file.masked):
            name = next((f.name for f in file.functions if f.start <= m.start() < f.end), None)
            use = "register" if m[0] == "register" else "asm"
            key = file.path, name, use
            used.add(key)
            if key not in allowed:
                problems.append(f"{file.path}:{file.line(m.start())}: {name or 'file scope'}: "
                                f"{use} needs an inline_asm.toml entry")
    for path, name, use in sorted(allowed - used, key=str):
        problems.append(f"{path}: {name or 'file scope'}: unused {use} entry in inline_asm.toml")
    return problems


def repository(files):
    with ALLOW.open("rb") as stream:
        config = tomllib.load(stream)
    if config.keys() - {"allow"}:
        raise ValueError("inline_asm.toml: expected [[allow]]")
    return check(files, config.get("allow", []))


if __name__ == "__main__":
    sys.exit(cxx_scan.report(repository))
