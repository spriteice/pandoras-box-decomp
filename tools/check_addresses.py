#!/usr/bin/env python3
"""Refuse numeric program addresses in game sources, including literal arithmetic."""
import operator
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cxx_expr
import cxx_scan
import hash_functions
import source_allow

ALLOW = cxx_scan.ROOT / "config/address_numbers.toml"
FOLD = {"+": operator.add, "-": operator.sub, "|": operator.or_}


def check(files, entries, functions, data):
    allowed = source_allow.Permissions(ALLOW, entries, "value", lambda value: type(value) is int)
    problems = []

    def visit(file, expr):
        args = [visit(file, arg) for arg in expr.args]
        if expr.op == "group" and len(args) == 1:
            return args[0]
        if expr.op in FOLD and None not in args:
            value = FOLD[expr.op](*args)
        elif expr.op in ("unary+", "unary-") and args and args[0] is not None:
            value = args[0] if expr.op == "unary+" else -args[0]
        else:
            value = cxx_expr.integer(expr.op)
        if value is not None and (value in data or value in functions):
            allowed.check(file, expr.start, value, problems,
                          f"program address {value:#x}: use the symbol")
        return value

    for file in files:
        for expr in cxx_expr.Parser(file.code).many():
            visit(file, expr)
        masked = file.masked.replace("\\\n", "  ")
        for _, _, start, end in cxx_expr.macros(file):
            for expr in cxx_expr.Parser(masked, start, end).many():
                visit(file, expr)
        for d in file.directives:
            if d.keyword in ("if", "elif"):
                for expr in cxx_expr.Parser(masked, d.start, d.end).many():
                    visit(file, expr)
    return problems + allowed.unused()


def repository(files):
    functions = hash_functions.load_manifest()
    layout, _ = hash_functions.load_layout(functions)
    start = min(s.address for s in layout.segments if s.section == ".data")
    end = max(s.end for s in layout.segments if s.section == ".bss")
    return check(files, source_allow.load(ALLOW), functions, range(start, end))


if __name__ == "__main__":
    sys.exit(cxx_scan.report(repository))
