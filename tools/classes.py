#!/usr/bin/env python3
"""Recover GCC 2.95 class layouts and check the class catalogue."""
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
import sys
import tomllib

import refmap
from refmap import hexaddr

ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "config/classes.toml"
SLOT = 2 * refmap.hf.WORD
LOW_HALF = 1 << 16
SIGN_BIT = LOW_HALF // 2
ARGS = "$a0 $a1 $a2 $a3 $t0 $t1 $t2 $t3".split()
VOLATILE = ARGS + "$v0 $v1 $t4 $t5 $t6 $t7 $t8 $t9 $at".split()
TABLE = "_vt$"
MEMORY = re.compile(r"(-?(?:0x[\da-fA-F]+|\d+))\((\$\w+)\)")
CONSTRUCTOR, DESTRUCTOR, OTHER = "constructor", "destructor", "other"


@dataclass
class Table:
    address: int
    delta: int
    slots: list
    installers: list = field(default_factory=list)

    def methods(self):
        return {s["function"] for s in self.slots}


def tables(mapping, problems):
    result = {}
    for f in mapping.findings:
        if f["kind"] == "vtable_nonstart":
            problems.append(f"{f['address']} {f['detail']}")
    for d in mapping.data.values():
        if d["kind"] != "vtable":
            continue
        entries = d["entries"]
        start = 0
        while start < len(entries):
            address = int(d["address"], 16) + start * SLOT
            head = entries[start]
            end = start + 1
            while end < len(entries) and entries[end]["function"]:
                end += 1
            methods = entries[start+1:end]
            if head["function"] or head["index"] or head["delta"] > 0:
                reason = "invalid null RTTI slot"
            elif not methods:
                reason = "null slot without methods"
            elif end == len(entries) or entries[end]["delta"] or entries[end]["index"]:
                reason = "missing zero terminator"
            elif any(s["delta"] != head["delta"] or s["index"] for s in methods):
                reason = "inconsistent adjustment or index"
            else:
                result[address] = Table(address, head["delta"],
                                        [dict(s, slot=i) for i, s in enumerate(methods, 1)])
                start = end + 1
                continue
            problems.append(f"{hexaddr(address)} {reason}")
            start = end if not methods else end + 1
    return result


# An origin and a byte displacement. An instruction address denotes a
# particular call result. Missing registers have no known value.
SECOND_HAND_LISTED = re.compile(r"Second-hand (\w+?)__(\w+) in config/symbol_addrs\.txt")
SECOND_HAND_PLACED = re.compile(r"Second-hand (\w+?)__(\w+) at (0x[0-9A-F]{8})")
THIS = ("this", 0)
CHARGE = ("charge", 0)
BIT = ("low bit", 0)
ZERO = ("constant", 0)


def constant(value):
    return value[1] if value and value[0] == "constant" else None


@dataclass
class Call:
    site: int
    target: str
    args: list


@dataclass
class Store:
    site: int
    table: int
    register: str
    offset: int
    origin: object
    displacement: int
    role: str = OTHER
    relocated: bool = False


@dataclass
class Trace:
    stores: list = field(default_factory=list)
    calls: list = field(default_factory=list)
    returns: list = field(default_factory=list)
    delete_test: bool = False


def assign(regs, op, args, target):
    """Evaluate just the copies, address formation and flag test we need."""
    dst = args[0]
    if dst == "$zero" or not dst.startswith("$"):
        return
    value = None
    if op in refmap.ACCESS["address"] and target is not None:
        value = ("constant", target)
    elif op in ("move", "daddu", "addu", "or", "por"):
        left = regs.get(args[1])
        if op == "move" or args[2] == "$zero":
            value = left
        elif args[1] == "$zero":
            value = regs.get(args[2])
    elif op in ("addiu", "addi", "daddiu", "ori", "andi"):
        left = regs.get(args[1])
        if left and re.fullmatch(r"-?" + refmap.NUMBER, args[2]):
            n = int(args[2], 0)
            if op == "andi":
                if left == CHARGE and n == 1:
                    value = BIT
            elif op == "ori":
                if constant(left) is not None:
                    value = ("constant", left[1] | n)
            else:
                value = (left[0], left[1] + n)
    elif op == "lui" and re.fullmatch(refmap.NUMBER, args[1]):
        value = ("constant", int(args[1], 0) << 16)
    if value is None:
        regs.pop(dst, None)
    else:
        regs[dst] = value


def trace(mapping, name, rows, known):
    """Propagate agreement at joins, including back edges and switch cases."""
    sites = mapping.sites[name]
    start = rows[0].address
    code = {r.address: (r.op, [s.strip() for s in r.arg.split(",")]) for r in rows}
    jumps = {int(j["address"], 16): [int(e["address"], 16) for e in
             mapping.data[j["table"]]["entries"]] for j in mapping.functions[name]["jump_sites"]
             if j["table"]}
    states = {}
    todo = []
    word = refmap.hf.WORD
    stores, calls, returns, tests = {}, {}, {}, {}

    def visit(pc, regs):
        if pc not in code:
            return
        # Different arms can share one sw with different table addresses.
        key = pc, frozenset((r, v) for r, v in regs.items() if constant(v) in known)
        if key in states:
            regs = dict(states[key].items() & regs.items())
            if regs == states[key]:
                return
        states[key] = regs.copy()
        todo.append(key)

    def execute(pc, regs):
        op, args = code[pc]
        target = sites.get((pc-start, refmap.matches.R_MIPS_LO16))
        if op == "sw":
            address = constant(regs.get(args[0]))
            if address not in known:
                return
            if match := MEMORY.fullmatch(args[1]):
                register, offset = match[2], int(match[1], 0)
                origin, base = regs.get(register, (None, 0))
            elif target is not None:
                register = args[1].split("(")[-1].rstrip(")")
                offset = (target + SIGN_BIT) % LOW_HALF - SIGN_BIT
                origin, base = "constant", target - offset
            else:
                return
            stores[pc, address] = Store(pc, address, register, offset, origin, base + offset,
                                        relocated=target is not None)
        elif op not in refmap.ACCESS["write"] and op not in ("mtc1", "qmtc2", "qmtc2.ni"):
            assign(regs, op, args, target)

    visit(start, {"$a0": THIS, "$a1": CHARGE, "$zero": ZERO, "$sp": ("stack", 0)})
    while todo:
        key = todo.pop()
        pc = key[0]
        regs = states[key].copy()
        op, args = code[pc]
        if op not in ("jal", "jalr", "jr", "j") and not (op.startswith("b") and op != "break"):
            execute(pc, regs)
            visit(pc + word, regs)
            continue
        target = args[-1]
        dest = mapping.symbols.get(target)
        after = pc + 2 * word
        # Branch-likely annuls its delay instruction on fall-through.
        likely = op.startswith("b") and op.endswith("l")
        if likely:
            visit(after, regs)
        if dest and (op in ("beqz", "beqzl")
                     or op in ("beq", "beql") and args[1] == "$zero"):
            tests[pc] = dest if regs.get(args[0]) == BIT else pc
        if pc + word in code:
            execute(pc + word, regs)
        if op in ("jal", "jalr") or (op == "j" and target in mapping.functions):
            values = [regs.get(a) for a in ARGS]
            if pc in calls:
                values = [a if a == b else None for a, b in zip(values, calls[pc].args)]
            calls[pc] = Call(pc, target, values)
            for reg in VOLATILE:
                regs.pop(reg, None)
            regs["$v0"] = (pc, 0)
            if op != "j":
                visit(after, regs)
        elif op == "jr":
            if target == "$ra":
                returns[pc] = regs.get("$v0")
            for address in jumps.get(pc, []):
                visit(address, regs)
        else:
            visit(dest, regs)
            if op not in ("b", "j") and not likely:
                visit(after, regs)
    # A class-specific delete can back up to an allocation header.
    delete_test = any(any(arg and arg[0] == "this" and arg[1] <= 0 for arg in call.args[:2])
                      and any(begin < call.site < end for begin, end in tests.items())
                      for call in calls.values())
    return Trace([stores[k] for k in sorted(stores)], [calls[k] for k in sorted(calls)],
                 list(returns.values()), delete_test)


def roles(traces, known):
    """Identify the primary vptr of this, excluding member objects."""
    destructors = {n for n, t in traces.items() if t.delete_test or any(
        s.origin == "this" and n in known[s.table].methods() for s in t.stores)}
    indices = defaultdict(set)
    for table in known.values():
        if not table.delta:
            for i, slot in enumerate(table.slots):
                indices[slot["function"]].add(i)
    # Some destructors forward the flag to a base which performs the test.
    # Others override a known destructor and only store its base table.
    while True:
        more = {n for n, t in traces.items() if any(
            c.target in destructors and c.args[:2] == [THIS, CHARGE] for c in t.calls)}
        for name in indices.keys() & traces.keys() - destructors:
            t = traces[name]
            if THIS in t.returns:
                continue
            for store in t.stores:
                base = known[store.table]
                if store.origin == "this" and not base.delta and any(
                        i < len(base.slots) and base.slots[i]["function"] in destructors
                        for i in indices[name]):
                    more.add(name)
        if more <= destructors:
            break
        destructors.update(more)
    owners = {}
    for name, t in traces.items():
        stores = [s for s in t.stores if s.origin == "this" and s.offset == s.displacement
                  and not known[s.table].delta]
        if name in destructors:
            role = DESTRUCTOR
        elif t.returns and all(v == THIS for v in t.returns):
            role = CONSTRUCTOR
        else:
            continue
        if stores:
            # GCC lays out a polymorphic base before later members.
            offset = min(s.displacement for s in stores)
            group = [s for s in stores if s.displacement == offset]
            owner = group[0] if role == DESTRUCTOR else group[-1]
            owners[name] = owner
            for s in group:
                s.role = role
        for s in t.stores:
            if s.origin == "this" and known[s.table].delta:
                s.role = role
    return owners


def destructor_bases(known, owners, bases, offsets, problems):
    # The implicit derived destructor can omit its own store. A unique
    # virtual slot identifies the object that entered the destructor.
    slots = defaultdict(set)
    for address, table in known.items():
        if not table.delta:
            for method in table.methods():
                slots[method].add(address)
    for name, store in owners.items():
        if store.role != DESTRUCTOR or len(slots[name]) != 1:
            continue
        child, = slots[name]
        if store.table == child:
            continue
        if offsets[child] and offsets[child] != {store.displacement}:
            problems.append(f"{hexaddr(child)} {name} destructor offset disagrees")
            continue
        offsets[child].add(store.displacement)
        bases[child][store.table].append(name)


def allocations(t, allocators, pool):
    sizes = {}
    requests = {}
    for call in t.calls:
        value = None
        if call.target in allocators:
            value = constant(call.args[allocators[call.target]])
        elif pool and call.target == pool[0]:
            requests[call.site, 0] = constant(call.args[0])
        elif pool and call.target == pool[1]:
            value = requests.get(call.args[0])
        if value and value > 0:
            sizes[call.site] = value
    return sizes


def evidence(traces, known, owners, allocators, pool):
    """Group successive changes to one vptr, including calls on that object."""
    bases = defaultdict(lambda: defaultdict(list))
    offsets = defaultdict(set)
    sizes = defaultdict(list)
    secondary = defaultdict(set)
    for t in traces.values():
        for s in t.stores:
            if not known[s.table].delta and (s.role != OTHER or type(s.origin) is int):
                offsets[s.table].add(s.offset)
    for name, t in traces.items():
        events = defaultdict(list)
        sizes_here = allocations(t, allocators, pool)
        for order, s in enumerate(t.stores, 1):
            table = known[s.table]
            table.installers.append(dict(function=name, site=hexaddr(s.site), order=order,
                                         register=s.register, offset=s.offset, role=s.role))
            if table.delta:
                if s.role != OTHER and name in owners:
                    secondary[s.table].add(owners[name].table)
                continue
            if s.role != OTHER or type(s.origin) is int:
                events[s.origin, s.displacement].append((s.site, s.table))
        for call in t.calls:
            callee = owners.get(call.target)
            obj = call.args[0]
            if not callee or obj is None:
                continue
            origin, adjustment = obj
            offset = callee.displacement
            location = origin, adjustment + offset
            same = obj == THIS and name in owners and owners[name].role == callee.role
            factory = type(origin) is int and callee.role == CONSTRUCTOR
            if same or factory:
                # The delay instruction executes before the callee.
                site = call.site + refmap.hf.WORD + 1
                events[location].append((site, callee.table))
            elif callee.role == CONSTRUCTOR and origin in ("constant", "stack", "this"):
                # Embedded, global or stack object with an inlined constructor.
                stores = [s for s in t.stores if s.site > call.site + refmap.hf.WORD
                          and (s.origin, s.displacement) == location and not known[s.table].delta]
                if stores and (origin != "this" or adjustment):
                    derived = stores[0].table
                    offsets[derived].add(offset)
                    if origin != "stack" and derived != callee.table:
                        bases[derived][callee.table].append(name)
        for (origin, offset), changes in events.items():
            changes.sort(reverse=origin == "this" and owners[name].role == DESTRUCTOR)
            for (first, a), (second, b) in zip(changes, changes[1:]):
                if first != second and a != b:
                    bases[b][a].append(name)
            # A store into a member of a larger allocation cannot size the member.
            if (origin in sizes_here and offset in offsets[changes[-1][1]]
                    and (len(changes) == 1 or changes[-1][0] != changes[-2][0])
                    and offset == min(d for o, d in events if o == origin)):
                sizes[changes[-1][1]].append(dict(function=name, site=hexaddr(origin),
                                                  size=sizes_here[origin]))
    return bases, offsets, sizes, secondary


def parents(known, bases, problems):
    """An inlined step may skip an intermediate vtable seen in another body."""
    result = {}
    for child, candidates in bases.items():
        ancestors = set()
        pending = list(candidates)
        while pending:
            for parent in bases.get(pending.pop(), {}):
                if parent not in ancestors:
                    ancestors.add(parent)
                    pending.append(parent)
        nearest = set(candidates) - ancestors
        count = len(known[child].slots)
        if any(len(known[p].slots) > count for p in candidates):
            reason = "shorter than base"
        elif child in ancestors or child in candidates:
            reason = "inheritance cycle"
        elif len(nearest) != 1:
            reason = "conflicting bases"
        else:
            result[child], = nearest
            continue
        problems.append(f"{hexaddr(child)} {reason} " + " ".join(map(hexaddr, sorted(candidates))))
    return result


def unique(values, address, kind, problems):
    if len(values) > 1:
        problems.append(f"{hexaddr(address)} conflicting {kind} {sorted(values)}")
    elif values:
        return next(iter(values))


def candidates(mapping, table, traces, symbols):
    strings = []
    names = table.methods()
    seen = set()
    for i in table.installers:
        name = i["function"]
        if name in seen:
            continue
        seen.add(name)
        names.add(name)
        texts = {int(x["address"], 16): x for x in mapping.functions[name]["strings"]}
        if not texts:
            continue
        for call in traces[name].calls:
            for reg, arg in zip(ARGS, call.args):
                address = constant(arg)
                if address in texts:
                    same = any(s.table == table.address and s.origin is not None
                               and (s.origin, s.displacement - s.offset) == call.args[0]
                               for s in traces[name].stores)
                    strings.append(dict(**texts[address], function=name, site=hexaddr(call.site),
                                        call=call.target, argument=reg, same_object=same))
    return strings, sorted(n for n in names & symbols.keys()
                           if not re.fullmatch(r"(?:func|handler)_[\dA-Fa-f]{8}", n))


def analyze(mapping, instructions, symbols, allocators, pool):
    problems = []
    known = tables(mapping, problems)
    references = {}
    for n, f in mapping.functions.items():
        refs = Counter()
        for r in f["references"]:
            address = int(r["address"], 16)
            if address in known and r["access"] == "address":
                refs[address] += r["count"]
        if refs:
            references[n] = refs
    needed = set(references)
    for n in references:
        f = mapping.functions[n]
        needed.update(f["called_by"] + f["tail_called_by"] + f["calls"])
    traces = {n: trace(mapping, n, instructions[n], known)
              for n in sorted(needed) if n in mapping.functions}
    for n, refs in references.items():
        missing = refs - Counter(s.table for s in traces[n].stores)
        for address, count in missing.items():
            problems.append(f"{n} {hexaddr(address)} {count} references without a traced store")
    owners = roles(traces, known)
    bases, offsets, sizes, secondary = evidence(traces, known, owners, allocators, pool)
    destructor_bases(known, owners, bases, offsets, problems)
    parent = parents(known, bases, problems)
    records, unassigned = {}, []
    for address, table in known.items():
        strings, names = candidates(mapping, table, traces, symbols)
        record = dict(vtable=hexaddr(address), slot_count=len(table.slots), delta=table.delta,
                      slots=table.slots, installers=table.installers, strings=strings, symbols=names)
        if table.delta:
            record["subobject_offset"] = -table.delta
            unassigned.append(record)
            continue
        base = parent.get(address)
        if base is not None:
            for slot, inherited in zip(table.slots, known[base].slots):
                slot["override"] = slot["function"] != inherited["function"]
        if not table.installers:
            problems.append(f"{hexaddr(address)} no observed installer")
        if not offsets[address]:
            offsets[address].update(s.offset for t in traces.values() for s in t.stores
                                    if s.table == address and not s.relocated and s.register != "$sp")
        record.update(base=base, base_evidence={hexaddr(k): sorted(set(v))
                                              for k, v in bases.get(address, {}).items()},
                      secondary=[], allocations=sizes[address],
                      size=unique({a["size"] for a in sizes[address]}, address, "sizes", problems),
                      vptr_offset=unique(offsets[address], address, "offsets", problems))
        records[address] = record
    orphans = []
    for item in unassigned:
        address = int(item["vtable"], 16)
        primary = unique(secondary[address], address, "primaries", problems)
        if primary is None:
            problems.append(f"{hexaddr(address)} no unique primary installed on this")
            orphans.append(item)
        else:
            records[primary]["secondary"].append(item)
    return records, orphans, problems


def placeholder(address):
    return f"Class_{address:08X}"


def validate(config):
    if set(config) != {"class"} or not isinstance(config["class"], list) or not config["class"]:
        raise ValueError("expected [[class]] tables")
    names, addresses = {}, set()
    for row in config["class"]:
        if (not isinstance(row, dict) or not {"name", "vtable"} <= row.keys()
                or row.keys() - {"name", "vtable", "base", "evidence", "secondary", "registered"}):
            raise ValueError(f"invalid class fields {row}")
        name, address = row["name"], row["vtable"]
        if not isinstance(name, str) or not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII):
            raise ValueError(f"invalid identifier {name}")
        if name in names:
            raise ValueError(f"duplicate class {name}")
        if "base" in row and not isinstance(row["base"], str):
            raise ValueError(f"{name} invalid base")
        names[name] = row.get("base")
        if "secondary" in row and (not isinstance(row["secondary"], list) or not row["secondary"]):
            raise ValueError(f"{name} expected secondary addresses")
        for value in [address, *row.get("secondary", [])]:
            if type(value) is not int or not 0 < value <= refmap.matches.WORD_MASK or value % SLOT:
                raise ValueError(f"{name} invalid vtable address {value}")
            if value in addresses:
                raise ValueError(f"{name} duplicate vtable {hexaddr(value)}")
            addresses.add(value)
        if name.startswith("Class_") and name != placeholder(address):
            raise ValueError(f"{name} incorrect placeholder")
        if "evidence" in row or name != placeholder(address):
            proof = row.get("evidence")
            if not isinstance(proof, str) or not proof.strip():
                raise ValueError(f"{name} missing evidence")
        if "registered" in row:
            entry = row["registered"]
            if (not isinstance(entry, dict) or entry.keys() != {"name", "evidence"}
                    or not all(isinstance(v, str) and v.strip() for v in entry.values())):
                raise ValueError(f"{name} registered needs a name and evidence")
    for name in names:
        visited = set()
        while name is not None:
            if name not in names:
                raise ValueError(f"undefined base {name}")
            if name in visited:
                raise ValueError(f"cycle at {name}")
            visited.add(name)
            name = names[name]
    return {row["vtable"]: row for row in config["class"]}


def table_class(symbol):
    """Split _vt$<class> or _vt$<class>$<base> into identifiers."""
    names = []
    for part in symbol.removeprefix(TABLE).split("$"):
        length = re.match(r"\d+", part)
        name = part[length.end():] if length else ""
        if not name or len(name) != int(length[0]):
            return []
        names.append(name)
    return names


def check_tables(rows, symbols):
    """Hold each table symbol to the catalogue, so config places one class at one address.

    Tables of two classes can be identical, so their bytes alone cannot show
    that a compiled table went to the wrong class."""
    by_name = {row["name"]: row for row in rows.values()}
    for symbol, entry in symbols.items():
        if not symbol.startswith(TABLE):
            continue
        names = table_class(symbol)
        row = by_name.get(names[0]) if len(names) in (1, 2) else None
        if entry.function or not row:
            yield f"{symbol}: expected the vtable of a class in config/classes.toml"
            continue
        expected = row.get("secondary", []) if len(names) == 2 else [row["vtable"]]
        if entry.address not in expected:
            yield (f"{symbol}: {hexaddr(entry.address)} is not "
                   f"{'a secondary' if len(names) == 2 else 'the primary'} vtable of {names[0]}")


def catalogue(records, existing):
    names = {a: existing.get(a, {}).get("name", placeholder(a)) for a in records}
    result = []
    for a, item in records.items():
        row = dict(name=names[a], vtable=a)
        if item["base"] is not None:
            row["base"] = names[item["base"]]
        if item["secondary"]:
            row["secondary"] = [int(s["vtable"], 16) for s in item["secondary"]]
        for key in ("evidence", "registered"):
            if key in existing.get(a, {}):
                row[key] = existing[a][key]
        result.append(row)
    return validate({"class": result})


def own_methods(item):
    """The class's installers and the slots it overrides or adds."""
    own = {i["function"] for i in item["installers"]}
    own.update(s["function"] for s in item["slots"] if s.get("override", True))
    return own


def name_proven(name, evidence, item, mapping):
    """Whether a second-hand method name can name the class itself.

    An inherited slot names a base, so only the class's own methods count. A method
    built from source has its compiled name in config/symbol_addrs.txt, so its
    second-hand name is cited with the address."""
    own = own_methods(item)
    listed = SECOND_HAND_LISTED.fullmatch(evidence)
    if listed:
        return listed[1] == name and f"{listed[1]}__{listed[2]}" in own & set(item["symbols"])
    placed = SECOND_HAND_PLACED.fullmatch(evidence)
    return bool(placed) and placed[1] == name and int(placed[3], 16) in {
        mapping.symbols.get(function) for function in own}


def registered_proofs(item, mapping, registrations):
    """Strings passed for the installed object to a configured registration call."""
    for entry in item["strings"]:
        argument = registrations.get(entry["call"])
        if entry["same_object"] and argument is not None and entry["argument"] == ARGS[argument]:
            target = hexaddr(mapping.symbols[entry["call"]])
            yield entry["text"], (f"Registered type, string {entry['address']} passed to "
                                  f"{target} at {entry['site']}")


def render(rows):
    lines = []
    for address in sorted(rows):
        row = rows[address]
        lines.append("[[class]]")
        for key in ("name", "vtable", "base", "secondary", "evidence", "registered"):
            if key not in row:
                continue
            value = row[key]
            if key == "vtable":
                text = hexaddr(value)
            elif key == "secondary":
                text = "[" + ", ".join(map(hexaddr, value)) + "]"
            elif key == "registered":
                text = ("{ " + ", ".join(f"{k} = {json.dumps(value[k], ensure_ascii=False)}"
                                         for k in ("name", "evidence")) + " }")
            else:
                text = json.dumps(value, ensure_ascii=False)
            lines.append(f"{key} = {text}")
        lines.append("")
    return "\n".join(lines)


def describe(records, rows):
    by_name = {row["name"]: row for row in rows.values()}
    for a, item in records.items():
        item["name"] = rows[a]["name"]
        item["evidence"] = rows[a].get("evidence")
        item["registered"] = rows[a].get("registered")
        item["base"] = rows[a].get("base")
        item["chain"] = []
        base = records[a]
        while base.get("base"):
            item["chain"].append(base["base"])
            base = by_name[base["base"]]


def block(item):
    def number(value):
        return hex(value) if value is not None else "unknown"

    lines = [f"{item.get('name', 'Unassigned secondary')} {item['vtable']}"]
    if "chain" in item:
        lines.append("  bases " + (" -> ".join(item["chain"]) or "none observed"))
        lines.append(f"  vptr {number(item['vptr_offset'])} size {number(item['size'])}")
        for address, functions in item["base_evidence"].items():
            lines.append(f"  base evidence {address} " + " ".join(functions))
        for alloc in item["allocations"]:
            lines.append("  allocation {function} {site} {size:#x}".format(**alloc))
        if item["evidence"]:
            lines.append("  " + item["evidence"])
        if item["registered"]:
            lines.append("  registered {name}: {evidence}".format(**item["registered"]))
    if item["delta"]:
        lines.append(f"  subobject +{item['subobject_offset']:#x}")
    lines.append(f"  {item['slot_count']} methods, RTTI delta {item['delta']}")
    for s in item["installers"]:
        lines.append("  {function} {role} #{order} {site} {offset:#x}({register})".format(**s))
    for s in item["slots"]:
        kind = (" override" if s["override"] else " inherited") if "override" in s else ""
        lines.append("  slot {slot} delta {delta} index {index} {function}".format(**s) + kind)
    for s in item["strings"]:
        lines.append("  {function} {site} {call} {argument} {address} ".format(**s)
                     + json.dumps(s["text"]))
    for n in item["symbols"]:
        lines.append(f"  named method or installer {n}")
    for s in item.get("secondary", []):
        lines.append("  secondary " + s["vtable"])
        lines.extend(block(s).splitlines()[1:])
    return "\n".join(lines) + "\n"


def allocation_calls(config, starts):
    def function(address):
        if type(address) is not int or address not in starts:
            raise ValueError(f"unknown allocation routine {address!r}")
        return starts[address]

    try:
        allocators = {}
        for entry in config["allocation"]:
            name = function(entry["address"])
            arg = entry["argument"]
            if name in allocators or type(arg) is not int or not 0 <= arg < len(ARGS):
                raise ValueError(f"invalid or duplicate size argument for {name}")
            allocators[name] = arg
        pool = tuple(function(config["pool"][key]) for key in ("selector", "allocate"))
    except (KeyError, TypeError) as error:
        raise ValueError(f"invalid class_calls.toml entry {error}") from error
    if not allocators or len(set(pool)) != len(pool) or set(pool) & allocators.keys():
        raise ValueError("missing or duplicate allocation routines")
    return allocators, pool


def registration_calls(config, starts):
    """Calls whose string argument registers the type of the object passed first."""
    result = {}
    for entry in config.get("registration", []):
        address, arg = entry.get("address"), entry.get("argument")
        why = entry.get("why")
        if type(address) is not int or address not in starts:
            raise ValueError(f"unknown registration routine {address!r}")
        if (starts[address] in result or type(arg) is not int or not 0 < arg < len(ARGS)
                or not isinstance(why, str) or not why.strip()):
            raise ValueError(f"invalid registration entry for {starts[address]}")
        result[starts[address]] = arg
    return result


@dataclass
class Catalogue:
    records: dict
    unassigned: list
    problems: list
    rows: dict
    registrations: dict


def load_rows():
    return validate(tomllib.loads(CONFIG.read_text(encoding="utf-8")))


def load(mapping, instructions, symbols, existing=None):
    """Recover named classes from an already loaded reference map."""
    if existing is None:
        existing = load_rows()
    calls = tomllib.loads((ROOT / "config/class_calls.toml").read_text(encoding="utf-8"))
    allocators, pool = allocation_calls(calls, mapping.starts)
    registrations = registration_calls(calls, mapping.starts)
    records, orphans, problems = analyze(mapping, instructions, symbols, allocators, pool)
    rows = catalogue(records, existing)
    describe(records, rows)
    return Catalogue(records, orphans, problems, rows, registrations)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--show", metavar="NAME_OR_0xADDRESS")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--write", action="store_true")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args(argv)
    try:
        existing = {}
        if CONFIG.exists() or args.check:
            original = CONFIG.read_text(encoding="utf-8")
            existing = validate(tomllib.loads(original))
        instructions = {}
        mapping, sha1, _, symbols = refmap.load(instructions=instructions)
        result = load(mapping, instructions, symbols, existing)
        records, orphans, problems = result.records, result.unassigned, result.problems
        rows, registrations = result.rows, result.registrations
        items = list(records.values()) + orphans
        if args.show is not None:
            for item in items:
                if (args.show == item.get("name") or
                        re.fullmatch("0[xX][0-9a-fA-F]+", args.show) and
                        any(int(t["vtable"], 16) == int(args.show, 16)
                            for t in [item, *item.get("secondary", [])])):
                    print(block(item), end="")
                    return 0
            raise ValueError(f"no class at {args.show}")
        output = ROOT / "build/classes"
        output.mkdir(parents=True, exist_ok=True)
        data = dict(executable=sha1, classes=list(records.values()), unassigned=orphans,
                    problems=problems)
        (output / "classes.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        report = "\n".join(block(i) for i in items)
        (output / "classes.txt").write_text(report + "\n".join(problems) + "\n", encoding="utf-8")
        if args.verbose:
            print(report, end="")
        if args.write:
            CONFIG.write_text(render(rows), encoding="utf-8")
        differences = []
        if args.check:
            for a, row in rows.items():
                if (row["name"] != placeholder(a)
                        and not name_proven(row["name"], row["evidence"], records[a], mapping)):
                    differences.append(f"{row['name']} evidence does not match the map")
                registered = row.get("registered")
                if registered and ((registered["name"], registered["evidence"]) not in
                                   registered_proofs(records[a], mapping, registrations)):
                    differences.append(f"{row['name']} registered name does not match the map")
            for a in sorted(rows.keys() | existing.keys()):
                if rows.get(a) != existing.get(a):
                    differences.append(f"{hexaddr(a)} expected {rows.get(a)}, found {existing.get(a)}")
            if not differences and render(rows) != original:
                differences.append("catalogue format or order differs, run --write")
        for problem in problems + differences:
            print(problem)
        all_tables = items + [t for v in records.values() for t in v["secondary"]]
        counts = Counter(i["role"] for t in all_tables for i in t["installers"])
        bases = sum("base" in row for row in rows.values())
        names = sum(r["name"] != placeholder(a) for a, r in rows.items())
        registered = sum("registered" in r for r in rows.values())
        print(f"{len(records)} classes, {len(all_tables)-len(records)} secondary "
              f"({len(orphans)} unassigned), {bases} bases, {len(rows)-bases} roots, "
              f"depth {max(len(v['chain']) for v in records.values())}, "
              f"{sum(v['size'] is not None for v in records.values())} sizes, "
              f"{names} named, {len(rows)-names} placeholders, {registered} registered")
        print(f"{sum(counts.values())} installs " + ", ".join(f"{n} {r}" for r, n in sorted(counts.items()))
              + f", {len(problems)} findings, {len(differences)} differences")
        return int(bool(differences))
    except (ValueError, OSError) as error:
        print(f"classes: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
