"""VU0 macro instructions: the vector unit as the EE core's coprocessor 2.

Vector registers are 128-bit integers with x in the low word. The arithmetic
and its range rules are those of the FPU (ee_common.fp_arithmetic).

Besides load, store and compare the caller supplies three callbacks:
vector_load(offset, size) and vector_store(offset, size, value) reach VU0's
4 KB data memory, and control(index, value=None) reads or writes a control
register that belongs to the hardware (vi26 up, without the reserved ones).

Time is counted in instructions, one a cycle. Q and the flags arrive some
cycles after the instruction that makes them. Reading them sooner, without
the vwaitq that waits for Q, raises Unmodelled. So do VU1's registers, which
VU0 sees above its data memory. Everything else takes effect at once.
vcallms and vcallmsr start a microprogram and are refused, so the interlock
bit of a transfer and vwaitq itself have nothing else to wait for.
"""
from dataclasses import dataclass, field

from ee_common import (DIV_ZERO, HIDDEN, INVALID, MAX_FLOAT, OVERFLOW, QUAD, SIGN, UNDERFLOW,
                       WORD, Registers, Unmodelled, Unsupported, fp_add, fp_arithmetic,
                       fp_integer, fp_key, fp_pack, fp_parts, signed, table)

OPCODES = {0x12: None, 0x36: "lqc2", 0x3e: "sqc2"}
MOVES = table((0, "- qmfc2 cfc2 - - qmtc2 ctc2"))
BRANCHES = table((0, "bc2f bc2t bc2fl bc2tl"))
# Indexed by the function field. The last four slots select the second table,
# indexed by the fd field and the low two function bits.
VECTOR = table(
    (0x00, "vaddx vaddy vaddz vaddw vsubx vsuby vsubz vsubw"),
    (0x08, "vmaddx vmaddy vmaddz vmaddw vmsubx vmsuby vmsubz vmsubw"),
    (0x10, "vmaxx vmaxy vmaxz vmaxw vminix vminiy vminiz vminiw"),
    (0x18, "vmulx vmuly vmulz vmulw vmulq vmaxi vmuli vminii"),
    (0x20, "vaddq vmaddq vaddi vmaddi vsubq vmsubq vsubi vmsubi"),
    (0x28, "vadd vmadd vmul vmax vsub vmsub vopmsub vmini"),
    (0x30, "viadd visub viaddi - viand vior - - vcallms vcallmsr"))
EXTENDED = 0x3c
VECTOR_EXTENDED = table(
    (0x00, "vaddax vadday vaddaz vaddaw vsubax vsubay vsubaz vsubaw"),
    (0x08, "vmaddax vmadday vmaddaz vmaddaw vmsubax vmsubay vmsubaz vmsubaw"),
    (0x10, "vitof0 vitof4 vitof12 vitof15 vftoi0 vftoi4 vftoi12 vftoi15"),
    (0x18, "vmulax vmulay vmulaz vmulaw vmulaq vabs vmulai vclipw"),
    (0x20, "vaddaq vmaddaq vaddai vmaddai vsubaq vmsubaq vsubai vmsubai"),
    (0x28, "vadda vmadda vmula - vsuba vmsuba vopmula vnop"),
    (0x30, "vmove vmr32 - - vlqi vsqi vlqd vsqd"),
    (0x38, "vdiv vsqrt vrsqrt vwaitq vmtir vmfir vilwr viswr"),
    (0x40, "vrnext vrget vrinit vrxor"))
MICROPROGRAMS = {"vcallms", "vcallmsr"}

LANES = "xyzw"
XYZ = 0b1110  # the destination mask has x in its high bit
ONE = 0x3f800000
W_ONE = ONE << 96
HALF = 0xffff
FLAG_LANES = 0b1111

# Control register numbers. Below them are the integer registers.
STATUS, MAC, CLIP, R, I, Q = 16, 17, 18, 20, 21, 22
STAT = 29
HARDWARE = {26, 27, 28, STAT, 31}
VU1_RUNNING = 1 << 8  # in the status of both units

INTEGERS = 16
STICKY = 6  # a status flag's distance to its sticky copy
STATUS_INVALID, STATUS_DIVIDE = 1 << 4, 1 << 5
STATUS_RANGE = 0xf
STATUS_FLAGS = (1 << 2 * STICKY) - 1
CLIP_FLAGS = (1 << 24) - 1
RANDOM = HIDDEN - 1

FLAG_LATENCY = 4
LATENCY = {"vdiv": 7, "vsqrt": 7, "vrsqrt": 13}
QUADWORD = 16
MEMORY = 4096
VU1_WINDOW = 0x4000

HANDLERS = {}


def handles(names):
    def register(fn):
        for item in names:
            HANDLERS[item] = fn
        return fn
    return register


@dataclass(slots=True)
class State:
    vf: Registers = field(default_factory=lambda: Registers(QUAD, W_ONE))
    vi: Registers = field(default_factory=lambda: Registers(HALF, 0, INTEGERS))
    acc: int = 0
    q: int = 0
    i: int = 0
    r: int = 0  # the 23 random bits
    status: int = 0
    mac: int = 0
    clip: int = 0
    clock: int = field(default=0, compare=False)
    ready: dict = field(default_factory=dict, compare=False)  # control register to clock

    def copy(self):
        other = State(acc=self.acc, q=self.q, i=self.i, r=self.r, status=self.status,
                      mac=self.mac, clip=self.clip, clock=self.clock, ready=dict(self.ready))
        other.vf[:] = self.vf[:]
        other.vi[:] = self.vi[:]
        return other


# mnemonic: (operation, second operand, whether the result goes to ACC)
ARITHMETIC = {f"v{op}{'a' * to_acc}{source}": (op, source, to_acc)
              for op in ("add", "sub", "mul", "madd", "msub", "max", "mini")
              for source in ("", *LANES, "q", "i") for to_acc in (False, True)}
ARITHMETIC = {n: ARITHMETIC[n] for n in (*VECTOR.values(), *VECTOR_EXTENDED.values())
              if n in ARITHMETIC}

# Fields that an encoding must leave at zero, as (names, mask of word bits).
DEST, FT, FS, FSF, FTF = 0xf << 21, 31 << 16, 31 << 11, 3 << 21, 3 << 23
HIGH_FT, HIGH_FS, HIGH_FD = 16 << 16, 16 << 11, 16 << 6
ZERO = {n: mask for names, mask in (
    ([n for n, (_, source, _) in ARITHMETIC.items() if source in ("q", "i")], FT),
    (["viadd", "visub", "viand", "vior"], DEST | HIGH_FT | HIGH_FS | HIGH_FD),
    (["viaddi"], DEST | HIGH_FT | HIGH_FS),
    (["vnop", "vwaitq"], DEST | FT | FS),
    (["vsqrt"], FS | FSF),
    (["vmtir"], FTF | HIGH_FT),
    (["vmfir", "vlqi", "vlqd"], HIGH_FS),
    (["vsqi", "vsqd"], HIGH_FT),
    (["vilwr", "viswr"], HIGH_FT | HIGH_FS),
    (["vrnext", "vrget"], FS),
    (["vrinit", "vrxor"], FT | FTF),
    (["qmfc2", "qmtc2", "cfc2", "ctc2"], 0x7fe),
) for n in names}


def dest(word):
    return word >> 21 & 15


def name(word):
    """Return the mnemonic, without its field suffix. None for a reserved word."""
    if word >> 26 != 0x12:
        return OPCODES[word >> 26]
    rs, rt, rd, fd, fn = word >> 21 & 31, word >> 16 & 31, word >> 11 & 31, word >> 6 & 31, word & 63
    if rs == 8:
        return BRANCHES.get(rt)
    if rs < 16:
        result = MOVES.get(rs)
    elif fn < EXTENDED:
        result = VECTOR.get(fn)
    else:
        result = VECTOR_EXTENDED.get(fd << 2 | fn & 3)
    if result in MICROPROGRAMS:
        raise Unsupported(word, "COP2")
    mask = dest(word)
    if (word & ZERO.get(result, 0)
            or result in ("vclipw", "vopmula", "vopmsub") and mask != XYZ
            or result == "vilwr" and mask.bit_count() != 1
            or result in ("cfc2", "ctc2")
            and not (rd < INTEGERS or rd in (STATUS, MAC, CLIP, R, I, Q) or rd in HARDWARE)):
        return None
    return result


# Instructions whose bits 21 to 24 are not a destination mask.
UNMASKED = {"viadd", "visub", "viand", "vior", "viaddi", "vnop", "vwaitq", "vdiv", "vsqrt",
            "vrsqrt", "vmtir", "vrinit", "vrxor"}


def spelling(mnemonic, word):
    """The mnemonic with its suffix, as a disassembler writes it."""
    if mnemonic in ("qmfc2", "qmtc2", "cfc2", "ctc2"):
        return mnemonic + (".i" if word & 1 else ".ni")
    if not mnemonic.startswith("v") or mnemonic in UNMASKED:
        return mnemonic
    suffix = "".join(LANES[k] for k in lanes(dest(word)))
    return f"{mnemonic}.{suffix}" if suffix else mnemonic


def lanes(mask):
    """The selected lane numbers, x first."""
    return [k for k in range(4) if mask & 8 >> k]


def split(value):
    return [value >> shift & WORD for shift in (0, 32, 64, 96)]


def merge(old, values, mask):
    for k in lanes(mask):
        shift = 32 * k
        old = old & ~(WORD << shift) | (values[k] & WORD) << shift
    return old


def field_of(value, index):
    return value >> 32 * index & WORD


def settled(c, i, index, what):
    """Refuse to read a control register that an earlier instruction still owes."""
    wait = c.vu.ready.get(index, 0) - c.vu.clock
    if wait > 0:
        raise Unmodelled(c.pc, i, f"{what} read {wait} cycles too early")


def vu1_busy(c):
    return bool(c.memory.control(STAT) & VU1_RUNNING)


@handles(("lqc2", "sqc2"))
def quadword(c, i):
    address = (c.gpr[i.rs] + i.imm) & WORD & ~(QUADWORD - 1)
    if i.mnemonic == "lqc2":
        c.vu.vf[i.rt] = c.memory.load(address, QUADWORD)
    else:
        c.memory.store(address, QUADWORD, c.vu.vf[i.rt])


@handles(("qmfc2", "qmtc2", "cfc2", "ctc2"))
def move(c, i):
    if i.mnemonic == "qmfc2":
        c.gpr[i.rt] = c.vu.vf[i.rd]
    elif i.mnemonic == "qmtc2":
        c.vu.vf[i.rd] = c.gpr[i.rt]
    elif i.mnemonic == "cfc2":
        c.write32(i.rt, read_control(c, i))
    else:
        write_control(c.vu, c.memory, i.rd, c.gpr[i.rt] & WORD)


def read_control(c, i):
    vu = c.vu
    if i.rd < INTEGERS:
        return vu.vi[i.rd]
    if i.rd in HARDWARE:
        return c.memory.control(i.rd)
    if i.rd in (STATUS, MAC, CLIP):
        settled(c, i, i.rd, "flags")
    elif i.rd == Q:
        settled(c, i, Q, "Q")
    return {STATUS: vu.status, MAC: vu.mac, CLIP: vu.clip, R: vu.r, I: vu.i, Q: vu.q}[i.rd]


def write_control(vu, memory, index, value):
    """The MAC flags and the plain status flags are read only."""
    if index < INTEGERS:
        vu.vi[index] = value
    elif index in HARDWARE:
        memory.control(index, value)
    elif index == STATUS:
        plain = (1 << STICKY) - 1
        vu.status = vu.status & plain | value & plain << STICKY
    elif index == CLIP:
        vu.clip = value & CLIP_FLAGS
    elif index == R:
        vu.r = value & RANDOM
    elif index == I:
        vu.i = value
    elif index == Q:
        vu.q = value


def second_operand(c, i, source):
    if source == "q":
        settled(c, i, Q, "Q")
        return [c.vu.q] * 4
    if source == "i":
        return [c.vu.i] * 4
    values = split(c.vu.vf[i.rt])
    return [values[LANES.index(source)]] * 4 if source else values


def compute(op, a, b, acc):
    """One lane's result, its range flags and those that reach only the sticky bits."""
    if op == "add":
        return *fp_add(a, b), 0
    if op == "sub":
        return *fp_add(a, b ^ SIGN), 0
    x, px = fp_parts(a)
    y, py = fp_parts(b)
    sign = (a ^ b) & SIGN
    if op == "msub":
        sign ^= SIGN
    product, flags = fp_pack(sign, x * y, px + py)
    if op == "mul" or flags & OVERFLOW:
        # A product out of range decides an accumulation by itself.
        return product, flags, 0
    return *fp_add(acc, product), flags


def finish(c, i, results, to_acc):
    """Write the selected lanes and set the flags. The other lanes' MAC flags clear."""
    vu = c.vu
    mask = dest(i.word)
    mac = sticky = 0
    values = [value for value, _, _ in results]
    for k in lanes(mask):
        value, flags, product_flags = results[k]
        found = ((not value & MAX_FLOAT) | bool(value & SIGN) << 4
                 | bool(flags & UNDERFLOW) << 8 | bool(flags & OVERFLOW) << 12)
        mac |= found << 3 - k
        sticky |= bool(product_flags & UNDERFLOW) << 2
    vu.mac = mac
    summary = sum(bool(mac >> 4 * k & FLAG_LANES) << k for k in range(4))
    vu.status = (vu.status & ~STATUS_RANGE) | summary | (summary | sticky) << STICKY
    for index in (STATUS, MAC):
        vu.ready[index] = max(vu.ready.get(index, 0), vu.clock + FLAG_LATENCY)
    if to_acc:
        vu.acc = merge(vu.acc, values, mask)
    else:
        vu.vf[i.sa] = merge(vu.vf[i.sa], values, mask)


@handles(ARITHMETIC)
def arithmetic(c, i):
    op, source, to_acc = ARITHMETIC[i.mnemonic]
    first = split(c.vu.vf[i.rd])
    second = second_operand(c, i, source)
    if op in ("max", "mini"):
        # These compare and copy bits, so a denormal survives. No flag changes.
        mask = dest(i.word)
        for k in lanes(mask):
            c.memory.compare(c.pc, first[k], second[k])
        select = max if op == "max" else min
        values = [select(pair, key=lambda v: signed(v ^ MAX_FLOAT if v & SIGN else v, 32))
                  for pair in zip(first, second)]
        c.vu.vf[i.sa] = merge(c.vu.vf[i.sa], values, mask)
    else:
        finish(c, i, [compute(op, *operands) for operands in zip(first, second, split(c.vu.acc))],
               to_acc)


@handles(("vopmula", "vopmsub"))
def outer_product(c, i):
    a, b = split(c.vu.vf[i.rd]), split(c.vu.vf[i.rt])
    a, b = [a[1], a[2], a[0], a[3]], [b[2], b[0], b[1], b[3]]
    op = "mul" if i.mnemonic == "vopmula" else "msub"
    finish(c, i, [compute(op, *operands) for operands in zip(a, b, split(c.vu.acc))],
           i.mnemonic == "vopmula")


@handles(("vabs", "vmove", "vmr32", *(f"v{op}{n}" for op in ("itof", "ftoi") for n in (0, 4, 12, 15))))
def convert(c, i):
    n = i.mnemonic
    values = split(c.vu.vf[i.rd])
    if n == "vabs":
        values = [v & MAX_FLOAT for v in values]
    elif n == "vmr32":
        values = values[1:] + values[:1]
    elif n != "vmove":
        bits = int(n[5:])
        if n.startswith("vftoi"):
            values = [fp_integer(v, bits) for v in values]
        else:
            values = [fp_pack(v & SIGN, abs(signed(v, 32)), -bits)[0] for v in values]
    c.vu.vf[i.rt] = merge(c.vu.vf[i.rt], values, dest(i.word))


@handles(("vclipw",))
def clip(c, i):
    vu = c.vu
    w = field_of(vu.vf[i.rt], 3)
    limit = fp_key(w & MAX_FLOAT)
    found = 0
    for k, value in enumerate(split(vu.vf[i.rd])[:3]):
        c.memory.compare(c.pc, value, w)
        found |= (fp_key(value) > limit) << 2 * k
        found |= (fp_key(value) < -limit) << 2 * k + 1
    vu.clip = (vu.clip << 6 | found) & CLIP_FLAGS
    vu.ready[CLIP] = vu.clock + FLAG_LATENCY


@handles(LATENCY)
def divide(c, i):
    """The divider. It sets I or D and leaves the arithmetic flags alone."""
    vu = c.vu
    a = field_of(vu.vf[i.rd], i.rs & 3)
    b = field_of(vu.vf[i.rt], i.rs >> 2 & 3)
    vu.q, flags = fp_arithmetic(i.mnemonic[1:] + ".s", a, b, 0)
    found = STATUS_INVALID * bool(flags & INVALID) | STATUS_DIVIDE * bool(flags & DIV_ZERO)
    vu.status = vu.status & ~(STATUS_INVALID | STATUS_DIVIDE) | found | found << STICKY
    # A second division waits for the first.
    done = max(vu.clock, vu.ready.get(Q, 0)) + LATENCY[i.mnemonic]
    vu.ready[Q] = done
    vu.ready[STATUS] = max(vu.ready.get(STATUS, 0), done)


@handles(("vwaitq", "vnop"))
def wait(c, i):
    if i.mnemonic == "vwaitq":
        vu = c.vu
        vu.clock = max(vu.clock, vu.ready.get(Q, 0))


@handles(("viadd", "visub", "viaddi", "viand", "vior"))
def integer(c, i):
    n, vi = i.mnemonic, c.vu.vi
    a, b = vi[i.rd], vi[i.rt]
    if n == "viaddi":
        vi[i.rt] = a + signed(i.sa, 5)
    else:
        vi[i.sa] = {"viadd": a + b, "visub": a - b, "viand": a & b, "vior": a | b}[n]


@handles(("vmtir", "vmfir"))
def cross(c, i):
    vu = c.vu
    if i.mnemonic == "vmtir":
        vu.vi[i.rt] = field_of(vu.vf[i.rd], i.rs & 3)
    else:
        vu.vf[i.rt] = merge(vu.vf[i.rt], [signed(vu.vi[i.rd], 16)] * 4, dest(i.word))


def local(c, i, index):
    """The byte offset of a quadword in VU0's data memory."""
    offset = index * QUADWORD
    if offset & VU1_WINDOW:
        raise Unmodelled(c.pc, i, "access to VU1's registers")
    return offset % MEMORY


def store_lanes(c, offset, values, mask):
    if mask == FLAG_LANES:
        whole = sum(value << 32 * k for k, value in enumerate(values))
        c.memory.vector_store(offset, QUADWORD, whole)
    else:
        for k in lanes(mask):
            c.memory.vector_store(offset + 4 * k, 4, values[k])


@handles(("vlqi", "vlqd", "vsqi", "vsqd"))
def stepped(c, i):
    """The pointer steps after a transfer (i) or before it (d), and wraps."""
    vu, n = c.vu, i.mnemonic
    pointer = i.rd if n.startswith("vlq") else i.rt
    before = vu.vi[pointer]
    after = (before + (1 if n.endswith("i") else -1)) & HALF
    offset = local(c, i, before if n.endswith("i") else after)
    if n.startswith("vlq"):
        value = c.memory.vector_load(offset, QUADWORD)
        vu.vf[i.rt] = merge(vu.vf[i.rt], split(value), dest(i.word))
    else:
        store_lanes(c, offset, split(vu.vf[i.rd]), dest(i.word))
    vu.vi[pointer] = after


@handles(("vilwr", "viswr"))
def integer_memory(c, i):
    vu, mask = c.vu, dest(i.word)
    offset = local(c, i, vu.vi[i.rd])
    if i.mnemonic == "vilwr":
        lane, = lanes(mask)
        vu.vi[i.rt] = c.memory.vector_load(offset + 4 * lane, 4)
    else:
        store_lanes(c, offset, [vu.vi[i.rt]] * 4, mask)


@handles(("vrinit", "vrxor", "vrget", "vrnext"))
def randomise(c, i):
    """R is the fraction of a float in [1, 2), stepped by a shift register."""
    vu, n = c.vu, i.mnemonic
    if n in ("vrinit", "vrxor"):
        seed = field_of(vu.vf[i.rd], i.rs & 3) & RANDOM
        vu.r = seed if n == "vrinit" else vu.r ^ seed
        return
    if n == "vrnext":
        vu.r = (vu.r << 1 & RANDOM) | (vu.r >> 4 ^ vu.r >> 22) & 1
    vu.vf[i.rt] = merge(vu.vf[i.rt], [ONE | vu.r] * 4, dest(i.word))
