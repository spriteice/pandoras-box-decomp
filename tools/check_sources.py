#!/usr/bin/env python3
"""Check near-miss comments and the exact scope of assembly exceptions."""
from dataclasses import dataclass
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cxx_scan
import source_allow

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


FAKE = re.compile(r"\bFAKEMATCH\b")


def markers(file, problems):
    """Validate all marker sites and count definitions, even with repeated markers."""
    ranges = list(near_ranges(file))
    above = {}
    for f in file.functions:
        comment = file.comment_above(f.start)
        near = any(f.start < end and f.end > start for start, end in ranges)
        if near and not DIFFERENCE.search(comment):
            problems.append(f"{file.path}:{file.line(f.start)}: {f.name}: "
                            "describe the near-miss difference directly above the definition")
        line = file.line(f.start)
        for n in range(line - len(comment.splitlines()), line):
            above[n] = f, near

    marked = set()
    for line, parts in file.comments.items():
        for _, part in parts:
            for marker in FAKE.finditer(part):
                where = f"{file.path}:{line}: FAKEMATCH"
                rest = part[marker.end():].removesuffix("*/")
                if not re.match(r":\s*\S", FAKE.split(rest)[0]):
                    problems.append(f"{where}: expected FAKEMATCH: <reason>")
                elif line not in above:
                    problems.append(f"{where} must be directly above a function definition")
                elif above[line][1]:
                    problems.append(f"{where} on a near miss")
                else:
                    marked.add(above[line][0].start)
    return len(marked)


def check(files, entries):
    allowed = source_allow.Permissions(ALLOW, entries, "uses",
                                       lambda use: use in ("asm", "register"), multiple=True)
    problems = []
    for file in files:
        markers(file, problems)
        for m in USES.finditer(file.masked):
            use = "register" if m[0] == "register" else "asm"
            allowed.check(file, m.start(), use, problems)
    return problems + allowed.unused()


def repository(files):
    return check(files, source_allow.load(ALLOW))


if __name__ == "__main__":
    sys.exit(cxx_scan.report(repository))
