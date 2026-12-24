"""Compare two placed EE functions on deterministic inputs. No ELF or compiler needed."""
from collections import Counter, defaultdict, deque
from dataclasses import dataclass, field
from hashlib import blake2b
from itertools import zip_longest
import struct

import ee_common
import r5900 as ee
import vu0

GP, SP, FP, RA = 28, 29, 30, ee.LINK
SAVED = (*range(16, 24), GP, SP, FP)
SAVED_FLOAT = range(20, 32)
NAMES = ("zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 "
         "s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra").split()
LINKS = {"jal", "jalr", "bltzal", "bgezal", "bltzall", "bgezall"}
MODES = {"QI", "HI", "SI", "DI", "TI", "SF"}
SPECIAL = (*range(17), -1, -2, ee.SIGN, ee.SIGN - 1, 0x3f800000, 0xbf800000,
           0x40000000, 0x3f000000, 0x00800000, 0x7f7fffff)
WORD = struct.Struct("<I")
DIVISION_TRAP = 0x1cd  # break 7


@dataclass(frozen=True)
class Config:
    stack: int
    heap: range
    return_address: int
    io: tuple
    minimum: int
    maximum: int
    steps: int
    vu0_memory: range

    @classmethod
    def read(cls, data):
        def values(row, *keys):
            if (not isinstance(row, dict) or set(row) != {*keys, "why"}
                    or not isinstance(row["why"], str) or not row["why"].strip()
                    or any(type(row[k]) is not int for k in keys)):
                raise ValueError(f"expected integer {keys} and nonempty why in {row}")
            return [row[k] for k in keys]

        def span(row):
            start, end = values(row, "start", "end")
            if not 0 <= start < end <= ee.WORD + 1 or (start | end) & 15:
                raise ValueError(f"invalid or unaligned range {row}")
            return range(start, end)

        if set(data) != set(cls.__annotations__) or not isinstance(data["io"], list) or not data["io"]:
            raise ValueError("invalid behaviour config keys or missing I/O ranges")
        args = {k: values(row, "value")[0] for k, row in data.items()
                if k not in ("heap", "io", "vu0_memory")}
        cfg = cls(**args, heap=span(data["heap"]), io=tuple(map(span, data["io"])),
                  vu0_memory=span(data["vu0_memory"]))
        if (not 0 < cfg.stack <= ee.WORD or cfg.stack % 16
                or not 0 <= cfg.return_address <= ee.WORD or cfg.return_address % 4
                or not 0 < cfg.minimum <= cfg.maximum or cfg.steps <= 0):
            raise ValueError("invalid stack, return address or budgets")
        if len(cfg.vu0_memory) != vu0.MEMORY:
            raise ValueError("VU0 data memory has the wrong size")
        return cfg


@dataclass(frozen=True)
class Call:
    args: tuple = ()  # (RTL hard register number, mode) pairs
    stack: int = 0
    result: str | None = None


@dataclass(frozen=True)
class Interface:
    calls: tuple = ()
    result: str | None = None
    line: int = 1


@dataclass(frozen=True)
class Image:
    start: int
    code: bytes
    overlays: tuple = ()  # (address, bytes) pairs
    rodata: tuple = ()  # disjoint ranges of private constants

    def decode(self):
        if not self.code or len(self.code) % WORD.size or self.start % WORD.size:
            raise ValueError("empty or misaligned function")
        result = {}
        for offset in range(0, len(self.code), WORD.size):
            pc = self.start + offset
            word, = WORD.unpack_from(self.code, offset)
            try:
                result[pc] = ee.decode(word)
            except ee.Unsupported as error:
                raise ee.Unsupported(word, error.reason, pc) from None
        return result


@dataclass(frozen=True)
class Snapshot:
    gp: int = 0
    readonly: tuple = ()
    writable: tuple = ()


def division_traps(code):
    """The compiler's break 7 on a zero divisor, in the delay slot of its own beql.

    GCC writes it with a division by a variable, even where the source has
    already excluded zero. The divide comes just before the pair or just after.
    """
    traps = set()
    for pc, ins in code.items():
        guard = code.get(pc - 4)
        if (ins.word == DIVISION_TRAP and guard and guard.mnemonic == "beql"
                and (guard.rt, guard.imm) == (0, 1)
                and any(divide and divide.mnemonic in ("div", "divu") and divide.rt == guard.rs
                        for divide in (code.get(pc - 8), code.get(pc + 4)))):
            traps.add(pc)
    return traps


def formed(code):
    """The word-aligned values the code builds from a lui and a low half.

    Mostly addresses, such as the head of a circular list. Any other value is
    a mask or a number, and only makes misaligned pointers. Pairs are read in
    address order without following branches, so one can be missed or made up.
    That only changes which inputs are tried.
    """
    high = {}
    found = set()
    for _, ins in sorted(code.items()):
        if ins.mnemonic == "lui":
            high[ins.rt] = ins.imm << 16
            continue
        if ins.rs in high and ins.mnemonic in ("addiu", "ori"):
            low = ins.imm if ins.mnemonic == "addiu" else ins.word & 0xffff
            word = (high[ins.rs] + low) & ee.WORD
            if word % WORD.size == 0:
                found.add(word)
        # A register that is written again no longer holds the high half.
        if ins.word >> 26 not in vu0.OPCODES:
            high.pop(ins.rt if ins.word >> 26 in ee.PRIMARY else ins.rd, None)
        elif ins.mnemonic in ("qmfc2", "cfc2"):
            high.pop(ins.rt, None)
    return found


def required(code):
    """A transfer's delay slot is real, even when it's the last nop."""
    targets = set()
    padding = set()
    for pc, ins in code.items():
        if ins.execute is not ee.branch:
            continue
        name = ins.mnemonic
        if name in ("j", "jal"):
            targets.add(((pc + 4) & 0xf0000000) | ((ins.word & 0x3ffffff) << 2))
        elif name not in ("jr", "jalr"):
            targets.add(pc + 4 + ins.imm * 4)
        if (name in ("j", "jr") or (name in ("beq", "beql") and ins.rs == ins.rt)
                or (name in ("bgez", "blez", "bgezl", "blezl") and not ins.rs)):
            pos = pc + 8
            if pos in code and not code[pos].word:
                padding.add(pos)
        elif name in ("jal", "jalr"):
            targets.add(pc + 8)
    # A terminating break also has no fallthrough and has no delay slot.
    end = max(code)
    if not code[end].word and end - 4 in code and code[end - 4].mnemonic == "break":
        padding.add(end)
    return code.keys() - (padding - targets)


def uses_vectors(code):
    return any(ins.word >> 26 in vu0.OPCODES for ins in code.values())


@dataclass
class Input:
    seed: int
    overrides: dict = field(default_factory=dict)
    initial: bool = False


def digest(*key):
    # Stable across Python versions, processes, hosts and access orders.
    return int.from_bytes(blake2b(str(key).encode("ascii"), digest_size=16).digest(), "little")


def number(raw):
    """A float from 1/256 up to 256, either sign.

    Most random words, pointers and small integers are floats so large or so
    small that every product of two is out of range. The low bits are zero, so
    that the word also serves as an aligned pointer.
    """
    exponent = ee_common.BIAS - 8 + (raw >> 27 & 15)
    return raw & ee.SIGN | exponent << ee_common.FRACTION | raw & ee.HIDDEN - 16


class Drawn(ee.Registers):
    """Registers whose generated values are drawn when first read.

    A call replaces all of VU0's registers and few of them are ever read.
    """
    def refill(self, draw):
        self.draw = draw
        self.written = set()
        self._values = [self.fixed] + [None] * (self.size - 1)

    def __getitem__(self, index):
        if self._values[index] is None:
            self._values[index] = self.draw(index) & self.mask
        return self._values[index]

    def __setitem__(self, index, value):
        super().__setitem__(index, value)
        self.written.add(index)

    def fields(self, name):
        """Both sides draw the same values, so one never written needs no drawing."""
        return {f"{name}{r}": self._values[r] if r in self.written else "not written"
                for r in range(1, self.size)}


class Values:
    def __init__(self, cfg, sample, immediates, words=(), vectors=False):
        self.cfg = cfg
        self.sample = sample
        self.vectors = vectors
        self.pool = immediates
        self.words = words
        # Ordered sets keep equal-valued sources and mutation order reproducible.
        self.sources = defaultdict(dict)
        self.mutations = {}

    def generate(self, source, kind="word"):
        raw = digest(self.sample.seed, *source)
        if source in self.sample.overrides:
            value = self.sample.overrides[source]
        elif self.vectors and self.sample.seed & 1 and kind in ("word", "float") and raw >> 8 & 3:
            # Every other seed fills three words in four with ordinary numbers.
            value = number(raw >> 32)
        elif kind == "float" and raw & 1:
            value = raw >> 32
        elif raw & 7 == 1 and self.words:
            value = self.words[(raw >> 8) % len(self.words)]
        elif raw & 1:
            heap = self.cfg.heap
            value = heap.start + 16 * ((raw >> 8) % (len(heap) // 16))
        else:
            pool = self.pool if raw & 6 == 0 and self.pool else SPECIAL
            value = pool[(raw >> 8) % len(pool)]
        if kind in ("DI", "TI"):
            mask = ee.DOUBLE if kind == "DI" else ee.QUAD
            if source not in self.sample.overrides and raw & 2:
                value = raw
            value &= mask
            self.sources[value & ee.DOUBLE][source] = None
            return value
        value &= ee.WORD
        self.sources[value][source] = None
        if kind == "gpr":
            value = ee.signed(value, 32) & ee.DOUBLE
            self.sources[value][source] = None
            value |= raw & ee.UPPER
        elif kind == "word":
            self.sources[ee.signed(value, 32) & ee.DOUBLE][source] = None
        return value

    def io_load(self, event, size):
        value = sum(self.generate(("io", event, i)) << (8 * i) for i in range(0, size, 4))
        if size < 4:
            bits = size * 8
            value &= (1 << bits) - 1
            source = ("io", event, 0)
            self.sources[value][source] = None
            self.sources[ee.signed(value, bits) & ee.DOUBLE][source] = None
        return value

    def registers(self, cpu, event, result=None):
        initial = event < 0
        for reg in range(1, 32):
            if reg in ((SP, GP, RA) if initial else SAVED):
                continue
            if reg == 2 and result and result != "SF":
                source = ("return", event, result)
                kind = result if result in ("DI", "TI") else "gpr"
                value = self.generate(source, kind)
                if result == "DI":
                    value |= digest(self.sample.seed, "upper", event) & ee.UPPER
                cpu.gpr[reg] = value
            else:
                cpu.gpr[reg] = self.generate(("gpr", event, reg), "gpr")
        for reg in range(32 if initial else SAVED_FLOAT.start):
            source = ("return", event, result) if reg == 0 and result == "SF" else ("fpr", event, reg)
            cpu.fpr[reg] = self.generate(source, "float")
        cpu.acc = self.generate(("acc", event), "float")
        cpu.hi = digest(self.sample.seed, "hi", event)
        cpu.lo = digest(self.sample.seed, "lo", event)
        cpu.sa = digest(self.sample.seed, "sa", event)
        cpu.fcr31 = digest(self.sample.seed, "fcr31", event)
        if self.vectors:
            self.vector_registers(cpu.vu, event)

    def vector_registers(self, vu, event):
        """Replace all of VU0's registers. Nothing is still on its way to one."""
        vu.vf.refill(lambda reg: self.vector(("vf", event, reg)))
        vu.vi.refill(lambda reg: self.generate(("vi", event, reg)))
        vu.acc = self.vector(("vacc", event))
        vu.q = self.generate(("q", event), "float")
        vu.i = self.generate(("i", event), "float")
        raw = digest(self.sample.seed, "vu flags", event)
        vu.r = raw & vu0.RANDOM
        vu.clip = raw >> 32 & vu0.CLIP_FLAGS
        vu.status = raw >> 64 & vu0.STATUS_FLAGS
        vu.mac = raw >> 96 & vu0.HALF
        vu.ready = {}

    def vector(self, source):
        return sum(self.generate((*source, k), "float") << 32 * k for k in range(4))

    def compare(self, pc, a, b):
        for operand, other in ((a, b), (b, a)):
            for source in self.sources.get(operand, ()):
                for delta in (0, 1, -1):
                    mask = ee.DOUBLE if source[-1] in ("DI", "TI") else ee.WORD
                    value = (other + delta) & mask
                    if value != operand & mask:
                        self.mutations[source, value] = None


@dataclass
class Event:
    kind: str
    fields: dict
    reads: set
    writes: set
    changes: dict
    call: Call | None = None

    def difference(self, other):
        if self.kind != other.kind:
            return f"{self.kind} vs {other.kind}"
        if self.fields.keys() != other.fields.keys():
            return f"{self.fields} vs {other.fields}"
        for key, a in self.fields.items():
            b = other.fields.get(key)
            if a != b:
                return f"{key} {display(a)} vs {display(b)}"
        for label, left, right in (("read", self.reads, other.reads),
                                   ("write", self.writes, other.writes)):
            if left != right:
                return ", ".join(f"{label} {a:#x}/{size} only {side}"
                                 for side, accesses in (("original", left - right),
                                                        ("candidate", right - left))
                                 for a, size in sorted(accesses))
        # The previous states and write sets agree. Checking just the last
        # value of each byte touched since then proves equal cumulative state.
        for address in sorted(self.changes.keys() | other.changes.keys()):
            a, b = self.changes.get(address), other.changes.get(address)
            if a != b:
                return f"byte {address:#x} {display(a)} vs {display(b)}"
        return ""


def display(value):
    return hex(value) if isinstance(value, int) else str(value)


def reg_value(cpu, reg, mode, frame):
    if mode == "SF":
        return f"$f{reg - 32}", cpu.fpr[reg - 32]
    value = cpu.gpr[reg] & (ee.QUAD if mode == "TI" else ee.DOUBLE)
    return "$" + NAMES[reg], "frame" if value in frame else value


# Plain jumps have no linking call_insn. At an external exit compare
# all EE argument registers and the caller's preserved state conservatively.
TAIL = Call(tuple((r, "TI") for r in range(4, 12)) + tuple((r, "SF") for r in range(44, 52)))
SYSCALL = Call(tuple((r, "DI") for r in range(3, 8)), result="DI")


class Run:
    def __init__(self, image, snapshot, values, trace):
        self.image = image
        self.values = values
        self.cfg = values.cfg
        self.trace = trace
        self.layers = ((image.start, image.code), *image.overlays, *snapshot.readonly)
        if values.sample.initial:
            self.layers += snapshot.writable
        self.cpu = ee.Cpu(self, pc=image.start, vu=vu0.State(
            vf=Drawn(ee.QUAD, vu0.W_ONE), vi=Drawn(vu0.HALF, 0, vu0.INTEGERS)))
        values.registers(self.cpu, -1)
        self.cpu.gpr[SP] = self.cfg.stack
        self.cpu.gpr[GP] = snapshot.gp
        self.cpu.gpr[RA] = self.cfg.return_address
        self.bottom = self.cfg.stack
        self.memory = {}
        self.words = {}
        self.reads = set()
        self.writes = set()
        self.changes = {}
        self.events = []
        self.coverage = set()
        self.steps = 0
        self.abnormal = None
        self.compare = values.compare
        self.vectors = values.vectors

    @property
    def frame(self):
        return range(self.bottom, self.cfg.stack)

    def fetch(self, pc):
        self.coverage.add(pc)
        offset = pc - self.image.start
        word, = WORD.unpack_from(self.image.code, offset)
        if self.trace is not None:
            self.trace.append(f"{pc:#x} {word:08x} {ee.decode(word).mnemonic}")
        return word

    def byte(self, addr):
        if addr in self.memory:
            return self.memory[addr]
        if addr in self.frame:
            return 0
        for start, data in self.layers:
            if 0 <= addr - start < len(data):
                return data[addr - start]
        base = addr & ~3
        if base not in self.words:
            self.words[base] = self.values.generate(("memory", base))
        return self.words[base] >> (8 * (addr - base)) & 255

    def load(self, addr, size):
        if any(addr in span for span in self.cfg.io):
            value = self.values.io_load(len(self.events), size)
            self.event("io", {"load": addr, "size": size, "value": value})
            return value
        if any(a not in self.frame and not any(a in span for span in self.image.rodata)
               for a in range(addr, addr + size)):
            self.reads.add((addr, size))
        return sum(self.byte(addr + i) << (8 * i) for i in range(size))

    def store(self, addr, size, value):
        if any(addr in span for span in self.cfg.io):
            self.event("io", {"store": addr, "size": size, "value": value})
            return
        for i, byte in enumerate(value.to_bytes(size, "little")):
            self.memory[addr + i] = byte
            if addr + i not in self.frame:
                self.writes.add((addr, size))
                self.changes[addr + i] = byte

    def vector_load(self, offset, size):
        return self.load(self.cfg.vu0_memory.start + offset, size)

    def vector_store(self, offset, size, value):
        self.store(self.cfg.vu0_memory.start + offset, size, value)

    def control(self, index, value=None):
        """VU0's hardware control registers have observable access order."""
        if value is None:
            value = self.values.generate(("control", len(self.events)))
            self.event("io", {"load": f"$vi{index}", "value": value})
            return value
        self.event("io", {"store": f"$vi{index}", "value": value})

    def event(self, kind, fields, call=None):
        event = Event(kind, fields, self.reads, self.writes, self.changes, call)
        if self.trace is not None:
            self.trace.append(f"event {len(self.events)} {event}")
        self.events.append(event)
        self.reads, self.writes, self.changes = set(), set(), {}

    def saved(self):
        fields = {"$" + NAMES[r]: self.cpu.gpr[r] for r in SAVED}
        fields.update({f"$f{r}": self.cpu.fpr[r] for r in SAVED_FLOAT})
        return fields

    def vector_fields(self):
        """Everything VU0 holds except the flags of its latest instruction."""
        if not self.vectors:
            return {}
        vu = self.cpu.vu
        fields = {**vu.vf.fields("$vf"), **vu.vi.fields("$vi")}
        fields.update({"$ACC": vu.acc, "$Q": vu.q, "$I": vu.i, "$R": vu.r, "clip flags": vu.clip,
                       "sticky flags": vu.status >> vu0.STICKY})
        return fields

    def call(self, kind, spec):
        cpu = self.cpu
        fields = {} if kind == "syscall" else {"target": cpu.pc}
        fields.update(reg_value(cpu, r, mode, self.frame) for r, mode in spec.args)
        for i in range(spec.stack):
            fields[f"stack+{i:#x}"] = self.byte((cpu.gpr[SP] + i) & ee.WORD)
        if kind == "tail":
            fields.update(self.saved())
            fields["$ra"] = cpu.gpr[RA] & ee.DOUBLE
        fields.update(self.vector_fields())
        self.event(kind, fields, spec)
        if kind != "tail":
            self.values.registers(cpu, len(self.events) - 1, spec.result)

    def execute(self, code, result, sites=None, peer=None):
        cpu = self.cpu
        link = None
        while True:
            if cpu.pc == self.cfg.return_address:
                fields = self.saved()
                if result:
                    reg = 32 if result == "SF" else 2
                    fields.update([reg_value(cpu, reg, result, self.frame)])
                fields.update(self.vector_fields())
                self.event("return", fields)
                return
            if cpu.pc & 3:
                self.abnormal = f"misaligned PC {cpu.pc:#x}"
                return
            if cpu.pc not in code:
                self.call("tail", TAIL)
                return
            if self.steps >= self.cfg.steps:
                self.abnormal = "step budget"
                return
            self.steps += 1
            pc = cpu.pc
            ins = code[pc]
            # The branch target can equal the fallthrough. Save the test
            # before a linking branch overwrites ra (possibly its own input).
            linking = ins.mnemonic in LINKS
            if linking and ins.mnemonic not in ("jal", "jalr"):
                negative = ee.signed(cpu.gpr[ins.rs], 64) < 0
                linking = negative == ins.mnemonic.startswith("bltz")
            try:
                cpu.step()
            except (ee.AddressError, ee.Unmodelled) as error:
                self.abnormal = str(error)
                return
            except ee.Trap as trap:
                if trap.reason != "syscall":
                    self.event("trap", {"kind": trap.reason, "code": trap.code})
                    return
                self.call("syscall", SYSCALL)
                cpu.resume()
            self.bottom = min(self.bottom, cpu.gpr[SP] & ee.WORD)
            if link is not None:
                # Arguments (and possibly an I/O event) in the slot come first.
                if cpu.pc & 3:
                    self.abnormal = f"misaligned call target {cpu.pc:#x}"
                    return
                index = len(self.events)
                if sites is not None:
                    spec = sites[link]
                elif index < len(peer.events) and peer.events[index].kind == "call":
                    spec = peer.events[index].call
                else:
                    # The event kind already differs. Finish in case both runs fault.
                    spec = Call()
                self.call("call", spec)
                cpu.pc = link + 8
                link = None
            elif linking:
                link = pc


@dataclass
class Verdict:
    status: str = "same"
    detail: str = ""
    inputs: int = 0
    compared: int = 0
    steps: int = 0
    coverage: tuple = ()

    def summary(self):
        coverage = " + ".join(f"{hit}/{total}" for hit, total in self.coverage) or "unavailable"
        status = f"{self.status} {self.detail}".rstrip()
        return (f"{status} | {self.inputs} inputs, {self.compared} compared, "
                f"{self.steps} steps, coverage {coverage}")


def difference(original, candidate):
    for index, (a, b) in enumerate(zip_longest(original.events, candidate.events)):
        if a is None or b is None:
            left = original.abnormal if a is None else a.kind
            right = candidate.abnormal if b is None else b.kind
            return "abnormal", f"event {index} {left} vs {right}"
        problem = a.difference(b)
        if problem:
            return b.kind, f"event {index} {b.kind} {problem}"
    return None


def check(original, candidate, interface, snapshot, cfg, seed=0, *, replay=None, trace=None):
    verdict = Verdict()
    sides = ("original", "candidate")
    codes = []
    for side, image in zip(sides, (original, candidate)):
        try:
            code = image.decode()
        except ee.Unsupported as error:
            verdict.status = "unsupported"
            verdict.detail = f"{side} {error}" + (" (VU0 microprogram)" if error.reason == "COP2" else "")
            return verdict
        if cfg.return_address in code:
            raise ValueError("return address inside function")
        codes.append(code)
    links = [pc for pc, ins in codes[1].items() if ins.mnemonic in LINKS]
    if len(links) != len(interface.calls):
        raise ValueError(f"dump line {interface.line}: {len(interface.calls)} call_insn, "
                         f"{len(links)} linking instructions")
    sites = dict(zip(links, interface.calls))
    pool = sorted({i.word & 0xffff if i.mnemonic in ("ori", "andi", "xori") else i.imm
                   for code in codes for i in code.values()
                   if (i.word >> 26 in ee.PRIMARY and i.mnemonic not in ("j", "jal"))
                   or i.word >> 26 == 1})
    words = sorted(set().union(*map(formed, codes)))
    needed = list(map(required, codes))
    missing = [s.copy() for s in needed]
    vectors = any(map(uses_vectors, codes))
    dropped = Counter()
    queue = deque()
    queued = set()
    for number in range(cfg.maximum):
        # Interleave fresh samples so a large comparison never starves exploration.
        sample = queue.popleft() if queue and number % 2 else Input(digest(seed, number), initial=number == 0)
        where = f"input {number} seed {sample.seed:#x}"
        log = trace if replay == number else None
        if log is not None:
            log.append(f"{where} overrides {sample.overrides}")
        runs = [Run(image, snapshot, Values(cfg, sample, pool, words, vectors), log)
                for image in (original, candidate)]
        if log is not None:
            log.append("candidate")
        runs[1].execute(codes[1], interface.result, sites=sites)
        if log is not None:
            log.append("original")
        runs[0].execute(codes[0], interface.result, peer=runs[1])
        selected = replay is None or number == replay
        if selected:
            verdict.inputs += 1
            verdict.steps += sum(run.steps for run in runs)
        if number == replay:
            # Earlier runs reconstructed the queue. Only report this sample.
            missing = [s.copy() for s in needed]
        if all(run.abnormal for run in runs):
            if replay == number:
                verdict.status = "dropped"
                verdict.detail = f"{where} {runs[0].abnormal} vs {runs[1].abnormal}"
                break
            dropped[runs[0].abnormal] += 1
            continue
        changed = any(m.intersection(run.coverage) for m, run in zip(missing, runs))
        if selected:
            verdict.compared += 1
            problem = difference(*runs)
            if problem:
                kind, message = problem
                verdict.status = f"differs: {kind}"
                verdict.detail = f"{where} {message}"
        for m, run in zip(missing, runs):
            m.difference_update(run.coverage)
        if verdict.detail or number == replay:
            break
        if replay is None and not any(missing) and verdict.compared >= cfg.minimum:
            break
        if changed:
            for run in runs:
                for source, value in run.values.mutations:
                    overrides = {**sample.overrides, source: value}
                    key = sample.seed, frozenset(overrides.items())
                    if key not in queued:
                        queued.add(key)
                        queue.append(Input(sample.seed, overrides))
    else:
        if replay is not None:
            raise ValueError("input outside configured budget")
        details = []
        for side, m, image in zip(sides, missing, (original, candidate)):
            if m:
                details.append(side + " " + ", ".join(f"+{pc - image.start:#x}" for pc in sorted(m)))
        # Search the whole budget for a zero divisor before accepting that none exists.
        traps = [m & division_traps(code) for m, code in zip(missing, codes)]
        if traps == missing and len(traps[0]) == len(traps[1]) and verdict.compared >= cfg.minimum:
            verdict.detail = "division traps never ran " + " ".join(details)
        else:
            verdict.status = "never ran" if details else "too few compared inputs"
            if dropped:
                reason, count = dropped.most_common(1)[0]
                details.append(f"({dropped.total()} inputs dropped, {count} of them: {reason})")
            verdict.detail = f"{where} " + " ".join(details)
    verdict.coverage = tuple((len(n) - len(m), len(n)) for n, m in zip(needed, missing))
    return verdict
