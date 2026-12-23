#!/usr/bin/env python3
"""Refuse fixed offsets through pointer casts and uses of padding."""
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cxx_expr
import cxx_scan
import source_allow

ALLOW = cxx_scan.ROOT / "config/offset_casts.toml"
PADDING = re.compile(r"\bpad[0-9A-F]+\b")
ENUM = re.compile(r"\benum\s*(?:\w+\s*)?\{([^{}]*)\}")
POINTER = re.compile(r"\b(\w+(?:::\w+)*)\s*(?:const\s*)?\*\s*(?:const\s+)?(\w+)\b")
MOVES = {"+", "-", "index"}
WRAPPERS = {"group", "cast", "unary&", "unary+", "unary-"}


def constant(expr, names):
    if expr.op in ("sizeof", "unarysizeof"):
        return True
    if not expr.args:
        return expr.op in names or cxx_expr.integer(expr.op) is not None
    if expr.op == "::":
        return expr.args[-1].op in names
    if pointer(expr):
        return False
    if expr.op in cxx_expr.PRECEDENCE or expr.op in (
            "group", "cast", "unary+", "unary-", "unary~", "unary!"):
        return all(constant(arg, names) for arg in expr.args)
    return False


def constants(files):
    names = set()
    initializers = []
    for file in files:
        for enum in ENUM.finditer(file.code):
            names.update(re.findall(r"(?:^|,)\s*(\w+)", enum[1]))
        for decl in file.decls:
            words = decl.words
            if ("const" in words and set(words[:-1]) <= cxx_expr.INTEGERS | {"static", "const"}
                    and not decl.function):
                end = file.code.index(";", decl.start)
                start = file.code.find("=", decl.start, end)
                if start >= 0:
                    initializers.append((words[-1], file.code[start + 1:end]))
        for name, params, start, end in cxx_expr.macros(file):
            if params is None:
                initializers.append((name, file.masked[start:end].replace("\\\n", "  ")))
    # Headers can follow their users in scan order.
    pending = [(name, list(cxx_expr.Parser(text).many())) for name, text in initializers]
    while True:
        found = {name for name, exprs in pending if len(exprs) == 1 and constant(exprs[0], names)}
        if found <= names:
            return names
        names.update(found)


def pointer(expr):
    # A reference cast reads the operand's address as another type.
    return expr.op == "cast" and expr.target.endswith(("*", "&"))


def whole_object(expr, locals_):
    if expr.op not in MOVES or len(expr.args) != 2:
        return False
    base = expr.args[0]
    while base.op == "group" and len(base.args) == 1:
        base = base.args[0]
    return not base.args and base.op in locals_


def violations(expr, structs, locals_, names):
    """Treat casts, parentheses, indexing and additions as one displacement.

    Indexing without & reads a value, so (T *)table[2] only casts the pointer
    it loads. A whole-object step is a new base, so its count cannot become a byte
    offset on the other side of a cast. Products such as i * stride are
    single terms. Check their subexpressions independently.
    """
    if expr.op not in MOVES and not pointer(expr):
        for arg in expr.args:
            yield from violations(arg, structs, locals_, names)
        return

    parts = []
    moves = 0
    through_cast = False

    def follow(node, sign, address=False):
        nonlocal moves, through_cast
        if whole_object(node, locals_):
            parts.append((node, sign))
        elif node.op == "index" and node is not expr and not address:
            parts.append((node, sign))
        elif node.op in MOVES and len(node.args) == 2:
            moves += 1
            follow(node.args[0], sign)
            follow(node.args[1], -sign if node.op == "-" else sign)
        elif pointer(node) and len(node.args) == 1:
            before = moves
            follow(node.args[0], sign, node.target.endswith("&"))
            # Any pointer cast around a move counts. In the other direction
            # a cast to a known object type establishes the stride.
            through_cast |= moves > before or node.target[:-1] not in structs
            if moves == before:
                # The cast itself is a base, even if its operand is a macro
                # parameter that would count as a constant in an offset.
                parts[-1] = node, sign
        elif node.op in WRAPPERS and len(node.args) == 1:
            follow(node.args[0], -sign if node.op == "unary-" else sign,
                   node.op == "unary&" or address and node.op == "group")
        else:
            parts.append((node, sign))

    follow(expr, 1)
    if moves and through_cast:
        offsets = [(term, sign) for term, sign in parts if constant(term, names)]
        if offsets and (len(parts) - len(offsets) <= 1 or not negative(offsets)):
            yield expr
    for part, _ in parts:
        # An index that was read still has a displacement of its own.
        for arg in (part,) if part.op == "index" and part is not expr else part.args:
            yield from violations(arg, structs, locals_, names)


def negative(offsets):
    # Sum literal terms. Without sizes or enum values only an entirely
    # subtracted symbolic adjustment is recognisable as an end-relative step.
    total = 0
    for term, sign in offsets:
        value = cxx_expr.integer(term.op)
        if value is None:
            return all(sign < 0 for _, sign in offsets)
        total += sign * value
    return total < 0


def check(files, entries):
    allowed = source_allow.Permissions(ALLOW, entries, "cast", source_allow.nonempty)
    names = constants(files)
    structs = {t.name for file in files for t in file.types if t.kind in ("struct", "class")}
    problems = []
    for file in files:
        members = {m.start for t in file.types for m in t.members}
        for match in PADDING.finditer(file.masked):
            if match.start() not in members:
                allowed.check(file, match.start(), match[0], problems, f"use of padding {match[0]}")

        def inspect(text, start, end, extra):
            for expr in cxx_expr.Parser(text, start, end).many():
                function = next((f for f in file.functions if f.start <= expr.start < f.end), None)
                locals_ = set()
                if function:
                    locals_ = {m[2] for m in POINTER.finditer(file.code, function.start, expr.start)
                               if m[1] in structs}
                for bad in violations(expr, structs, locals_, names | extra):
                    cast = " ".join(text[bad.start:bad.end].split())
                    allowed.check(file, bad.start, cast, problems, f"raw offset: {cast}")

        inspect(file.code, 0, len(file.code), set())
        for _, params, start, end in cxx_expr.macros(file):
            inspect(file.masked.replace("\\\n", "  "), start, end, set(re.findall(r"\w+", params or "")))
    return problems + allowed.unused()


def repository(files):
    return check(files, source_allow.load(ALLOW))


if __name__ == "__main__":
    sys.exit(cxx_scan.report(repository))
