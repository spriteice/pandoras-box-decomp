#!/usr/bin/env python3
"""Pick related game functions and write a map, assembly and first draft."""
import argparse
from collections import defaultdict
from dataclasses import dataclass, replace
from itertools import islice
from pathlib import Path
import re
import shlex
import shutil
import sys
import tempfile
import time
import tomllib

import branch_align
import check_matches
import classes
import proc
import r5900
import refmap
from refmap import hexaddr
import setup_distro
import setup_toolchain
import unit_layout
import unit_pieces

ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "config/batch.toml"
KINDS = ("cop2", "assembly", "initialiser", "fragment")
LIMITS = ("functions", "instructions", "span")
LIST_SIZE = 10
ERROR_LIMIT = 500
TRAPS = set("break syscall teq teqi tne tnei tge tgeu tgei tgeiu tlt tltu tlti tltiu".split())
UNSUPPORTED = {"COP2": "cop2", "COP0": "assembly", "reserved": "assembly"}


@dataclass(frozen=True)
class Limits:
    functions: int
    instructions: int
    span: int


@dataclass(frozen=True)
class Config:
    limits: Limits
    reasons: dict  # blocked kind -> why
    first: tuple = ()  # address ranges to finish before the rest
    compiled: frozenset = frozenset()  # starts that only look handwritten
    within: range | None = None  # pick only pieces whose first open function lies here
    claimed: frozenset = frozenset()  # starts another open batch has claimed


def validate(config):
    def positive(value):
        return type(value) is int and value > 0

    def entries(key, *fields):
        rows = config.get(key, [])
        if not isinstance(rows, list):
            raise ValueError(f"{key} must be an array of tables")
        for row in rows:
            why(row)
            if row.keys() != {"why", *fields} or not all(positive(row[f]) for f in fields):
                raise ValueError(f"invalid {key} entry {row}")
        return rows

    def why(row):
        if not isinstance(row, dict) or not isinstance(row.get("why"), str) or not row["why"].strip():
            raise ValueError(f"missing why in {row}")
        return row["why"].strip()

    limits = config.get("limits")
    rows = config.get("blocked", [])
    if (config.keys() - {"limits", "blocked", "first", "compiled"} or not isinstance(rows, list)
            or not isinstance(limits, dict) or limits.keys() != set(LIMITS)):
        raise ValueError("batch.toml needs [limits] with functions, instructions and span, "
                         "and optional [[first]], [[blocked]] and [[compiled]]")
    for key, row in limits.items():
        why(row)
        if row.keys() != {"value", "why"} or not positive(row["value"]):
            raise ValueError(f"invalid limit {key}: {row}")
    reasons = {}
    for row in rows:
        reason = why(row)
        kind = row.get("kind")
        if kind not in KINDS or kind in reasons:
            raise ValueError(f"unknown or repeated blocked kind {kind}")
        if row.keys() - {"kind", "why", "issue"} or not positive(row.get("issue", 1)):
            raise ValueError(f"invalid blocked entry {row}")
        reasons[kind] = reason + (f" (#{row['issue']})" if "issue" in row else "")
    first = tuple(range(row["start"], row["end"]) for row in entries("first", "start", "end"))
    if not all(first):
        raise ValueError("a [[first]] range is empty")
    compiled = [row["address"] for row in entries("compiled", "address")]
    if len(compiled) != len(set(compiled)):
        raise ValueError("repeated [[compiled]] address")
    return Config(Limits(**{k: row["value"] for k, row in limits.items()}), reasons,
                  first, frozenset(compiled))


def near_misses(compiler, layout, symbols):
    near = set()
    for source in check_matches.sources():
        normal, has_near = compiler.compile(source, "check")
        if has_near:
            name = source.relative_to("src").with_suffix("").as_posix()
            segments = layout.units.get(name, {})
            normal = unit_pieces.bind(normal, name, segments, symbols, ROOT)
            _, added = check_matches.near_functions(compiler, source, normal, name, segments, symbols)
            near.update(added)
    return near


def fragment(f, insns):
    if any(f[key] for key in ("called_by", "tail_called_by", "address_taken_by",
                              "pointed_to_by", "vtables")):
        return False
    for i in reversed(range(len(insns))):
        op = insns[i].op
        if op != "nop":
            return not (branch_align.is_branch(op) or op in TRAPS
                        or i and branch_align.is_branch(insns[i-1].op))
    # A removed function can leave a nop delay slot and its alignment nop.
    return bool(insns)


def code_blocks(mapping, game, asm):
    """Use the verified text for decoding and splat's annotations for handwritten code."""
    blocked = defaultdict(set)
    files = {asm / mapping.functions[n]["file"] for n in game}
    seen = set()
    for fn in branch_align.functions(sorted(files), mapping.text.address,
                                     mapping.text.address + mapping.text.size):
        name = fn.name
        if name not in game:
            continue
        seen.add(name)
        f = mapping.functions[name]
        if len(fn.insns) * refmap.hf.WORD != f["size"]:
            raise ValueError(f"{name}: incomplete branch alignment input")
        if fn.handwritten:
            blocked[name].add("assembly")
        if fragment(f, fn.insns):
            blocked[name].add("fragment")
        offset = mapping.symbols[name] - mapping.text.address
        for word, in refmap.matches.U32.iter_unpack(mapping.text.data[offset:offset+f["size"]]):
            try:
                r5900.decode(word)
            except r5900.Unsupported as error:
                blocked[name].add(UNSUPPORTED[error.reason])
    if game - seen:
        raise ValueError(f"missing assembly for {min(game - seen)}")
    return blocked


def allow_compiled(mapping, blocked, compiled):
    """Lift the assembly block where review found compiled code. Refuse stale entries."""
    for addr in sorted(compiled):
        name = mapping.starts.get(addr)
        if "assembly" not in blocked.get(name, ()):
            raise ValueError(f"[[compiled]] {hexaddr(addr)} is not a game function blocked as assembly")
        blocked[name].discard("assembly")


class Membership:
    """Class roles and the functions that would emit each primary's tables."""
    def __init__(self, mapping, catalogue, ordinary):
        self.roles = defaultdict(lambda: defaultdict(list))
        self.members = defaultdict(set)
        self.items = {}
        self.emits = defaultdict(set)  # emitter -> functions in the tables' slots
        self.tables = defaultdict(set)  # emitter -> primaries whose tables it emits
        tables = {}
        for item in [*catalogue.records.values(), *catalogue.unassigned]:
            key = item["vtable"]
            self.items[key] = item
            emitter = None
            slots = set()
            for table in [item, *item.get("secondary", [])]:
                for slot in table["slots"]:
                    slots.add(slot["function"])
                    if not slot.get("override", True):
                        continue
                    name = slot["function"]
                    kind = "override" if slot.get("override") else "slot"
                    if table is not item:
                        kind = f"secondary {table['vtable']} {kind}"
                    self.roles[name][key].append(f"{kind} {slot['slot']}")
                    self.members[key].add(name)
                    if table is item and not item["delta"] and name in ordinary and not emitter:
                        emitter = name
                for store in table["installers"]:
                    name, role = store["function"], store["role"]
                    self.roles[name][key].append(f"installs {table['vtable']} ({role})")
                    if role in (classes.CONSTRUCTOR, classes.DESTRUCTOR):
                        self.members[key].add(name)
            if emitter:
                self.emits[emitter] |= slots
                self.tables[emitter].add(key)
            # Include references into a table, even when a label contains several.
            for table in [item, *item.get("secondary", [])]:
                start = int(table["vtable"], 16)
                for i in range(table["slot_count"] + 2):  # RTTI and terminator
                    tables[start + i * classes.SLOT] = key, emitter, slots
        for name, f in mapping.functions.items():
            for ref in f["references"]:
                addr = int(ref["address"], 16)
                if match := tables.get(addr - addr % classes.SLOT):
                    key, emitter, slots = match
                    if not emitter:
                        self.emits[name] |= slots
                        self.tables[name].add(key)
                    if key not in self.roles[name]:
                        self.roles[name][key].append("references table")


def pieces(order, groups, local, span):
    """Overlapping intervals guide the pick. They do not mark unit boundaries."""
    position = {name: i for i, name in enumerate(order)}
    ends = list(range(len(order)))
    for members in groups:
        indices = sorted(position[n] for n in members if n in position)
        for left, right in zip(indices, indices[1:]):
            if right - left <= span:
                ends[left] = max(ends[left], right)
    for users in local:
        indices = [position[n] for n in users if n in position]
        if indices and max(indices) - min(indices) <= span:
            left = min(indices)
            ends[left] = max(ends[left], max(indices))
    start = end = 0
    result = []
    for i, last in enumerate(ends):
        end = max(end, last)
        if i == end:
            result.append(order[start:i+1])
            start = i + 1
    return result


def total(count, noun):
    return f"{count} {noun}" + ("" if count == 1 else "s")


@dataclass
class Batch:
    start: str
    names: list
    instructions: int
    unresolved: set
    outside: set
    anchor: str = ""

    def totals(self, *, callers=True):
        fields = [total(len(self.names), "function"), total(self.instructions, "instruction"),
                  total(len(self.unresolved), "unresolved callee")]
        if callers:
            fields.append(total(len(self.outside), "outside caller"))
        return ", ".join(fields)


def callee_order(names, calls, address):
    """Walk roots and callees in address order, emitting each cycle together.

    Tarjan's algorithm finishes each component after all its callees. Inside
    a recursive component there is no callee-first order, so use addresses.
    """
    allowed = set(names)
    index, low = {}, {}
    stack, active = [], set()

    def visit(n):
        index[n] = low[n] = len(index)
        stack.append(n)
        active.add(n)
        for k in sorted(calls[n] & allowed, key=address):
            if k not in index:
                yield from visit(k)
                low[n] = min(low[n], low[k])
            elif k in active:
                low[n] = min(low[n], index[k])
        if low[n] == index[n]:
            group = []
            while n in active:
                k = stack.pop()
                active.remove(k)
                group.append(k)
            yield from sorted(group, key=address)

    for name in names:
        if name not in index:
            yield from visit(name)


class Picker:
    def __init__(self, mapping, cut, catalogue, near, blocked, config):
        self.mapping = mapping
        self.address = mapping.symbols.__getitem__
        self.limits = limits = config.limits
        self.first = config.first
        self.within = config.within
        self.near = near
        self.game = {n for a, n in mapping.starts.items() if a in cut.region}
        self.inline = {n for n in self.game if cut.initialiser < self.address(n) < cut.stub}
        special = {mapping.starts[a] for a in (cut.initialiser, cut.stub)}
        self.ordinary = self.game - self.inline - special
        self.classes = Membership(mapping, catalogue, self.ordinary)
        self.blocked = {}
        self.done = {n for n, f in mapping.functions.items() if f["decompiled"]}
        for n in self.game:
            kinds = set(blocked.get(n, ()))
            if n in special:
                kinds.add("initialiser")
            if active := kinds & config.reasons.keys():
                self.blocked[n] = {k: config.reasons[k] for k in sorted(active)}
        self.free = self.game - self.done - near - self.blocked.keys()
        self.calls = {}
        self.callers = {}
        self.labels = {}
        self.count = {}
        for n, f in mapping.functions.items():
            self.calls[n] = set(f["calls"] + f["tail_calls"])
            self.callers[n] = set(f["called_by"] + f["tail_called_by"])
            self.labels[n] = {r["symbol"] for r in f["references"] if r["section"] in refmap.DATA}
            self.count[n] = f["size"] // refmap.hf.WORD
        # Calls, addresses, pointer tables and vtable slots each need a copy of an inline function.
        needs = {n: self.calls[n] | self.classes.emits.get(n, set()) for n in self.calls}
        for n in self.inline:
            for user in mapping.functions[n]["address_taken_by"]:
                needs[user].add(n)
        for d in mapping.data.values():
            if d["kind"] == "pointer_table":
                for use in d["referenced_by"]:
                    needs[use["function"]].update(d["points_to"])
        self.needs = {n: names & self.inline & self.free for n, names in needs.items()}
        # A function waits when its group holds a claimed one: only one batch may write that.
        if unknown := config.claimed - {self.address(n) for n in self.game}:
            raise ValueError(f"claimed {hexaddr(min(unknown))} is not the start of a game function")
        claimed = {mapping.starts[a] for a in config.claimed}
        self.waiting = {n: found for n in self.free
                        if (found := claimed.intersection(self.additions(n, set())))}
        self.free -= self.waiting.keys()
        # Calls through an inline body also constrain its caller's writing order.
        self.dependencies = {}
        for n in self.game - self.inline:
            deps = self.calls[n].copy()
            for k in self.additions(n, set())[:-1]:
                deps.update(self.calls[k])
            self.dependencies[n] = deps
        self.order = sorted(self.ordinary, key=self.address)
        local = [{n} | self.callers[n] for n in self.order]
        local.extend({r["function"] for r in d["referenced_by"]} for d in mapping.data.values()
                     if d["section"] in (".data", ".bss"))
        self.pieces = pieces(self.order, self.classes.members.values(), local, limits.span)
        # Keep the two initialisation positions out of ordinary ties.
        self.pieces.extend([n] for n in sorted(special, key=self.address))
        self.order.extend(sorted(special, key=self.address))
        self.index = {n: i for i, group in enumerate(self.pieces) for n in group}
        self.position = {n: i for i, n in enumerate(self.order)}
        self.available = [[n for n in group if n in self.free] for group in self.pieces]
        self.shared = defaultdict(set)
        for key, members in self.classes.members.items():
            for n in members:
                self.shared[n].add(key)

    def state(self, n):
        if n not in self.mapping.functions:
            return "unknown target"
        if n in self.done:
            return "decompiled"
        if n in self.near:
            return "near miss"
        if n not in self.game:
            return self.mapping.functions[n]["region"] or "outside game"
        if n in self.blocked:
            return "blocked " + " ".join(f"{k} - {v}" for k, v in self.blocked[n].items())
        if n in self.waiting:
            others = sorted(self.waiting[n] - {n}, key=self.address)
            return "claimed" if n in self.waiting[n] else "needs claimed " + ", ".join(others)
        return "not decompiled"

    def around(self, query):
        n = self.mapping.starts.get(int(query, 16)) if re.fullmatch(r"0[xX][\da-fA-F]+", query) else query
        if n not in self.game:
            raise ValueError(f"no game function at {query}")
        if n in self.inline:
            callers = sorted(self.callers[n], key=self.address)
            raise ValueError(f"{n} is inline, callers: {', '.join(callers) or 'none'}")
        group = self.grow(self.index[n])
        if n not in self.free:
            notice = f"{n}: {self.state(n)}, using its position"
            print(notice, file=sys.stderr)
            if group:
                group.anchor = notice
        return group

    def links(self, i, chosen):
        return sum(len(self.shared[a] & self.shared[b]) + len(self.labels[a] & self.labels[b])
                   + (a in self.calls[b]) + (b in self.calls[a])
                   for a in self.available[i] for b in chosen)

    def neighbour(self, left, right, chosen):
        choices = []
        for edge, step in ((left, -1), (right, 1)):
            pos = self.position[self.pieces[edge][0 if step < 0 else -1]]
            i = edge + step
            while 0 <= i < len(self.pieces):
                other = self.position[self.pieces[i][-1 if step < 0 else 0]]
                if abs(pos - other) > self.limits.span:
                    break
                if self.available[i]:
                    choices.append(i)
                    break
                i += step
        return max(choices, key=lambda i: (self.links(i, chosen), i), default=None)

    def additions(self, name, chosen):
        """Keep each inline chain with the first function that needs it."""
        pending = [name]
        group = set()
        while pending:
            n = pending.pop()
            if n not in group and n not in chosen:
                group.add(n)
                pending.extend(self.needs[n])
        inline = sorted(group - {name}, key=self.address)
        return [*callee_order(inline, self.calls, self.address), name]

    def grow(self, start):
        left = right = i = start
        names = []
        chosen = set()
        instructions = 0
        while i is not None:
            left, right = min(i, left), max(i, right)
            for n in callee_order(self.available[i], self.dependencies, self.address):
                group = self.additions(n, chosen)
                cost = sum(self.count[k] for k in group)
                # The first group always goes in, or no batch could ever hold it.
                if names and (len(names) + len(group) > self.limits.functions
                              or instructions + cost > self.limits.instructions):
                    break
                names.extend(group)
                chosen.update(group)
                instructions += cost
            else:
                if len(names) < self.limits.functions and instructions < self.limits.instructions:
                    i = self.neighbour(left, right, chosen)
                    continue
            break
        if not names:
            return None
        # Growth can bring in a callee from another piece. Preserve the pick
        # order except where such a dependency moves a group ahead of its caller.
        if len(names) > 1:
            roots = [n for n in names if n not in self.inline]
            names = []
            for n in callee_order(roots, self.dependencies, self.address):
                names.extend(self.additions(n, set(names)))
        # A near miss already has its declaration in the source.
        unresolved = (set().union(*(self.calls[n] for n in names))
                      & (self.game - chosen - self.done - self.near))
        outside = set().union(*(self.callers[n] for n in names)) - chosen
        return Batch(self.pieces[start][0], names, instructions, unresolved, outside)

    def ordered(self):
        """Batches by the address of each piece's first open function, the first areas ahead."""
        def key(i):
            addr = self.address(self.available[i][0])
            return not any(addr in area for area in self.first), addr

        for i in sorted((i for i, group in enumerate(self.available) if group), key=key):
            if self.within is None or self.address(self.available[i][0]) in self.within:
                yield self.grow(i)


def load(config):
    instructions = {}
    mapping, _, layout, symbols = refmap.load(instructions=instructions)
    catalogue = classes.load(mapping, instructions, symbols)
    del instructions
    cut, = [s for s in layout.units.values() if isinstance(s, unit_layout.Cut)]
    game = {n for a, n in mapping.starts.items() if a in cut.region}
    blocked = code_blocks(mapping, game, ROOT / "asm")
    allow_compiled(mapping, blocked, config.compiled)
    build = ROOT / "build"
    created = not build.exists()
    if created:
        build.mkdir()
    try:
        with tempfile.TemporaryDirectory(dir=build) as tmp:
            compiler = check_matches.game_compiler(Path(tmp).relative_to(ROOT))
            near = near_misses(compiler, layout, symbols)
    finally:
        if created:
            build.rmdir()
    return Picker(mapping, cut, catalogue, near, blocked, config)


def original(mapping, names, labels):
    """Copy glabel and dlabel lines through the last row, including alignment nops."""
    files = {}
    chunks = []
    padded = {}
    starts = {}
    line = 1
    for section, group in ((".text", names), (".rodata", labels), (".data", labels)):
        heading = True
        for n in group:
            if section != ".text" and mapping.data[n]["section"] != section:
                continue
            if heading:
                chunks.append(f".section {section}\n\n")
                line += 2
                heading = False
            file, first, last = mapping.locations[n]
            if file not in files:
                files[file] = (ROOT / "asm" / file).read_bytes().decode().splitlines(True)
            block = files[file][first-1:last]
            starts[n] = line
            line += len(block) + 1
            if section == ".text":
                fn, = branch_align.parse(block)
                _, padded[n] = branch_align.classify(fn.insns)
            chunks.append("".join(block))
            if not block[-1].endswith("\n"):
                chunks.append("\n")
            chunks.append("\n")
    return "".join(chunks), padded, starts


def draft(path, names, cfg):
    directory = setup_distro.m2c_path(cfg)
    if problem := setup_distro.m2c_problem(directory, cfg["commit"]):
        raise ValueError(problem)
    result = proc.run(["python3", "-B", directory / "m2c.py", "-t", "mipsee-gcc-c++",
                       "--no-cache", path])
    failed = set(re.findall(r"^Decompilation failure in function (\S+):$", result.stdout, re.M))
    other = re.search(r"^(?:Internal error|Decompilation failure:|/\* OSError)", result.stdout, re.M)
    if (other or not failed.issubset(names) or result.returncode not in (0, 1)
            or result.returncode and not failed):
        detail = (result.stderr or result.stdout).strip()
        raise ValueError(f"m2c exited {result.returncode}: {detail[:ERROR_LIMIT]}")
    if result.stderr:
        print(result.stderr, end="", file=sys.stderr)
    header = ("// m2c first draft. Control flow and field offsets are guesses.\n"
              "// Never commit this as source. Check every guess against functions.s.\n\n")
    return header + result.stdout, [n for n in names if n in failed]


def claim(p, batch):
    """The line for the issue. Another thread passes these addresses to --claimed."""
    return "Functions: " + " ".join(hexaddr(p.address(n)) for n in batch.names)


def report(p, batch, command, labels, padded, starts, failures, warnings):
    mapping = p.mapping
    chosen = set(batch.names)
    limits = p.limits
    lines = [command]
    if batch.anchor:
        lines.append(batch.anchor)
    lines.extend([
        f"Starting piece at {batch.start}. Pieces guide selection only.",
        f"{len(p.ordinary & p.free)} of {len(p.ordinary)} ordinary functions available. "
        f"{sum(map(bool, p.available))} starting pieces.",
        batch.totals(),
        claim(p, batch),
        f"Limits: {limits.functions} functions, {limits.instructions} instructions, "
        f"span {limits.span} ordinary positions.",
        "m2c skipped" if failures is None else "m2c failures: " + (", ".join(failures) or "none"),
        *warnings,
        "", "Writing order",
        "A padded label needs a loop statement before it. See docs/compiler-survey.md.",
    ])
    keys = set()
    for i, n in enumerate(batch.names, 1):
        file, number, _ = mapping.locations[n]
        kind = "inline" if n in p.inline else "ordinary" if n in p.ordinary else "initialisation"
        f = mapping.functions[n]
        lines.extend(["", f"{i}. {n} {f['address']} ({kind}, {f['size']:#x} bytes, "
                      f"{p.count[n]} instructions)",
                      f"  functions.s:{starts[n]}  asm/{file}:{number}  callers: {len(p.callers[n])}"])
        if p.calls[n]:
            lines.append("  calls " + ", ".join(sorted(p.calls[n], key=p.address)))
        for addr, role in sorted((a, k) for k, addresses in padded[n].items() for a in addresses):
            lines.append(f"  padded {hexaddr(addr)} {role}")
        for key, roles in p.classes.roles[n].items():
            keys.add(key)
            item = p.classes.items[key]
            lines.append(f"  {item.get('name', key)} " + ", ".join(dict.fromkeys(roles)))
        for key in sorted(p.classes.tables[n]):
            item = p.classes.items[key]
            addresses = [key, *(t["vtable"] for t in item.get("secondary", []))]
            lines.append(f"  emits the vtable of {item.get('name', key)}: {', '.join(addresses)}")
    lines.extend(["", "Shared labels"])
    for label in labels:
        users = {r["function"] for r in mapping.data[label]["referenced_by"]}
        if len(users & chosen) >= 2:
            inside = ", ".join(n for n in batch.names if n in users)
            outside = ", ".join(sorted(users - chosen, key=p.address))
            lines.append(f"  {label} used by {inside}. Outside: {outside or 'none'}")
    if keys:
        lines.extend(["", "Classes"])
        for key in sorted(keys):
            lines.extend(["", classes.block(p.classes.items[key]).rstrip()])
    lines.extend(["", "Callees outside the batch"])
    for n in sorted(set().union(*(p.calls[k] for k in chosen)) - chosen, key=p.address):
        lines.append(f"  {hexaddr(p.address(n))} {n} - {p.state(n)}")
    if labels:
        lines.extend(["", "Data"])
        for label in labels:
            file, number, _ = mapping.locations[label]
            copy = f"functions.s:{starts[label]}  " if label in starts else ""
            lines.extend(["", f"{copy}asm/{file}:{number}",
                          refmap.block_text(label, mapping.data[label]).rstrip()])
    lines.extend(["", "Skipped inside the ordinary address range"])
    positions = [p.position[n] for n in chosen - p.inline]
    for n in p.order[min(positions):max(positions)+1]:
        if n not in chosen:
            reason = p.state(n) if n not in p.free else "batch limit"
            lines.append(f"  {hexaddr(p.address(n))} {n} - {reason}")
    lines.extend(["", "Full function references"])
    for n in batch.names:
        lines.extend(["", refmap.block_text(n, mapping.functions[n]).rstrip()])
    return "\n".join(lines) + "\n"


def write(p, batch, command, no_draft):
    folder = ROOT / "build/batch" / f"{p.address(batch.names[0]):08X}"
    folder.parent.mkdir(parents=True, exist_ok=True)
    labels = sorted(set().union(*(p.labels[n] for n in batch.names)), key=p.address)
    assembly, padded, starts = original(p.mapping, batch.names, labels)
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        output = Path(tmp) / "batch"
        output.mkdir()
        path = output / "functions.s"
        path.write_bytes(assembly.encode())
        failures = None
        warnings = []
        if not no_draft:
            text, failures = draft(path, batch.names, setup_toolchain.load()["m2c"])
            (output / "draft.cpp").write_bytes(text.encode())
            warnings = [f"Check M2C_ERROR at draft.cpp:{i}"
                        for i, line in enumerate(text.splitlines(), 1) if "M2C_ERROR" in line]
        text = report(p, batch, command, labels, padded, starts, failures, warnings)
        (output / "map.txt").write_bytes(text.encode())
        if folder.exists():
            shutil.rmtree(folder)
        output.rename(folder)
    return folder.relative_to(ROOT), failures


def hex_address(text):
    if not re.fullmatch(r"0[xX][\da-fA-F]+", text):
        raise argparse.ArgumentTypeError(f"{text} is not a 0x address")
    return int(text, 16)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--around", metavar="NAME_OR_0xADDRESS")
    mode.add_argument("--list", action="store_true", help="list the next ten starting pieces")
    parser.add_argument("--within", nargs=2, type=hex_address, metavar=("0xSTART", "0xEND"),
                        help="pick only where the first open function lies in this range")
    parser.add_argument("--claimed", nargs="+", type=hex_address, default=[], metavar="0xADDRESS",
                        help="leave out functions another thread has claimed")
    parser.add_argument("--functions", type=int, metavar="N")
    parser.add_argument("--instructions", type=int, metavar="N")
    parser.add_argument("--no-draft", action="store_true", help="skip m2c")
    argv = sys.argv[1:] if argv is None else argv
    args = parser.parse_args(argv)
    if args.within and args.around is not None:
        parser.error("--around already names the place, so it takes no --within")
    start = time.monotonic()
    try:
        config = validate(tomllib.loads(CONFIG.read_text(encoding="utf-8")))
        for key in ("functions", "instructions"):
            value = getattr(args, key)
            if value is not None:
                if value <= 0:
                    raise ValueError(f"--{key} must be positive")
                config = replace(config, limits=replace(config.limits, **{key: value}))
        if args.within:
            config = replace(config, within=range(*args.within))
            if not config.within:
                raise ValueError("the --within range is empty")
        config = replace(config, claimed=frozenset(args.claimed))
        p = load(config)
        if args.around is not None:
            batch = p.around(args.around)
        elif args.list:
            for b in islice(p.ordered(), LIST_SIZE):
                print(f"{hexaddr(p.address(b.start))} --around {b.start}: {b.totals()}")
            return 0
        else:
            batch = next(p.ordered(), None)
        if not batch:
            raise ValueError("no pickable batch within the span and limits")
        command = shlex.join(["sh", "tools/limit.sh", "python3", "tools/batch.py", *argv])
        folder, failures = write(p, batch, command, args.no_draft)
        status = "m2c skipped" if failures is None else total(len(failures), "m2c failure")
        print(claim(p, batch))
        print(f"{batch.totals(callers=False)}, {status}, {folder}/, {time.monotonic()-start:.2f}s")
        return 0
    except (KeyError, OSError, ValueError) as error:
        print(f"batch: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
