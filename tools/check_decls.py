#!/usr/bin/env python3
"""Check declaration ownership, include paths and names of unknown fields."""
from collections import defaultdict
from pathlib import Path
import posixpath
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import cxx_scan

UNKNOWN = re.compile(r"(?:m_?|_)?(?:unk|pad)", re.I)
FIELD = re.compile(r"(?:unk|pad)([0-9A-F]+)")
OFFSET = re.compile(r"//\s*0[xX]([0-9a-fA-F]+)\b")
GAME = "include/game/"
QUALIFIERS = {"const", "volatile", "struct", "class", "enum", "union"}
BUILTINS = {"signed", "unsigned", "long", "short", "int", "char", "double", "float"}


def includes(files, problems):
    paths = {file.path for file in files}
    graph = defaultdict(set)
    for file in files:
        for d in file.directives:
            if d.keyword != "include":
                continue
            loc = f"{file.path}:{file.line(d.start)}"
            if d.args.startswith("<"):
                problems.append(f"{loc}: no SDK or system headers are supplied")
                continue
            quoted = re.fullmatch(r'"([^"]+)"', d.args)
            if not quoted:
                problems.append(f'{loc}: expected #include "..."')
                continue
            for base in (posixpath.dirname(file.path), "include"):
                path = posixpath.normpath(posixpath.join(base, quoted[1]))
                if path in paths:
                    graph[file.path].add(path)
                    break
            else:
                problems.append(f"{loc}: cannot find {d.args}")
    return graph


def reachable(graph, path):
    seen = set()
    todo = [path]
    while todo:
        here = todo.pop()
        if here not in seen:
            seen.add(here)
            todo.extend(graph[here])
    return seen


def parameter_type(words):
    # Ignore names and defaults when comparing prototypes. Handle callback
    # declarators separately from names preceding array suffixes.
    if "(" in words:
        return re.sub(r"\( \* \w+ \)", "( * )", " ".join(words))
    end = words.index("[") if "[" in words else len(words)
    if (end >= 2 and words[end - 1].isidentifier() and words[end - 1] not in QUALIFIERS | BUILTINS
            and set(words[:end - 1]) - QUALIFIERS and words[end - 2] != "::"):
        del words[end - 1]
    return " ".join(words)


def signature(function):
    params = []
    words = []
    depth = 0
    default = False
    for word in function.params.split() + [","]:
        if depth == 0 and word == ",":
            if words and words != ["void"]:
                params.append(parameter_type(words))
            words = []
            default = False
        elif depth == 0 and word == "=":
            default = True
        else:
            if word in ("(", "[", "{"):
                depth += 1
            elif word in (")", "]", "}"):
                depth -= 1
            if not default:
                words.append(word)
    return function.name, tuple(params)


def check(files):
    problems = []
    graph = includes(files, problems)
    types = {}
    declarations = {}
    references = defaultdict(set)
    for file in files:
        for word in re.findall(r"\b[A-Za-z_]\w*", file.masked):
            references[word].add(file.path)
        for typ in file.types:
            loc = f"{file.path}:{file.line(typ.start)}"
            if typ.name in types:
                problems.append(f"{loc}: {typ.name} already defined in {types[typ.name]}")
            types[typ.name] = file.path
        definitions = {signature(f) for f in file.functions}
        for decl in file.decls:
            loc = f"{file.path}:{file.line(decl.start)}"
            if decl.function:
                name = decl.function.name
                key = signature(decl.function)
                if file.source and key in definitions:
                    continue
            elif decl.external:
                name = decl.external
                key = name, None
            else:
                continue
            if not file.path.startswith(GAME):
                problems.append(f"{loc}: declare {name} in a header under {GAME}")
            elif key in declarations:
                problems.append(f"{loc}: {name} already declared in {declarations[key]}")
            else:
                declarations[key] = file.path

    for file in files:
        for typ in file.types:
            loc = f"{file.path}:{file.line(typ.start)}"
            others = references[typ.name.split("::")[-1]] - {file.path}
            if others and not file.path.startswith(GAME):
                problems.append(f"{loc}: {typ.name} named in {min(others)} belongs under {GAME}")
            for member in typ.members:
                unknown = UNKNOWN.match(member.name)
                where = f"{file.path}:{member.line}: {typ.name}::{member.name}"
                if unknown and not FIELD.fullmatch(member.name):
                    problems.append(f"{where}: expected unk<OFFSET> or pad<OFFSET> in upper-case hex")
                if (unknown or OFFSET.match(member.comment)) and not file.path.startswith(GAME):
                    problems.append(f"{where}: move the type to a header under {GAME} for layout checks")
        if not file.source:
            continue
        included = reachable(graph, file.path)
        for f in file.functions:
            parent = f.name.rpartition("::")[0]
            header = types.get(parent) or declarations.get(signature(f))
            if header and header not in included:
                problems.append(f"{file.path}:{file.line(f.start)}: {f.name} must include {header}")
    return problems


if __name__ == "__main__":
    sys.exit(cxx_scan.report(check))
