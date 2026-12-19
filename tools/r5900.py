#!/usr/bin/env python3
"""EE user-mode instruction interpreter and split decoder survey.

The CPU has a separate instruction fetch path. The caller supplies fetch(pc),
load(address, size), store(address, size, value) and compare(pc, a, b).
Memory values are little-endian unsigned integers. Comparisons expose raw
operand bits, including sign-extended immediates and unmodified FPU inputs.
See fp_arithmetic for the floating-point model.
"""
import argparse
from collections import Counter
from dataclasses import dataclass, field
from functools import cache
from math import isqrt
import struct
import sys
import tomllib

WORD = (1 << 32) - 1
DOUBLE = (1 << 64) - 1
QUAD = (1 << 128) - 1
UPPER = QUAD ^ DOUBLE
SIGN = 1 << 31
LINK = 31


def signed(value, width):
    sign = 1 << (width - 1)
    return (value & (sign - 1)) - (value & sign)


def clamp(value, low, high):
    return min(high, max(low, value))


class Fault(Exception):
    def __init__(self, pc, instruction, reason):
        self.pc = pc
        self.instruction = instruction
        self.reason = reason
        super().__init__(reason if pc is None else f"{pc:#x}: {reason}")


class Unsupported(Fault):
    def __init__(self, word, reason, pc=None):
        self.word = word
        super().__init__(pc, word, reason)


class AddressError(Fault):
    def __init__(self, pc, instruction, address):
        self.address = address
        super().__init__(pc, instruction, f"misaligned address {address:#x}")


class Trap(Fault):
    def __init__(self, pc, instruction, reason, code=None):
        self.code = code
        super().__init__(pc, instruction, reason)


class DelaySlotError(Fault):
    pass


# Each row is indexed by the indicated field. Dashes are holes, including
# opcode slots that only exist on other MIPS processors.
def table(*rows):
    return {start + i: name for start, row in rows
            for i, name in enumerate(row.split()) if name != "-"}


PRIMARY = table(
    (0x02, "j jal beq bne blez bgtz"),
    (0x08, "addi addiu slti sltiu andi ori xori lui"),
    (0x14, "beql bnel blezl bgtzl daddi daddiu ldl ldr"),
    (0x1e, "lq sq"),
    (0x20, "lb lh lwl lw lbu lhu lwr lwu"),
    (0x28, "sb sh swl sw sdl sdr swr cache"),
    (0x30, "- lwc1 - pref - - - ld"),
    (0x38, "- swc1 - - - - - sd"))
SPECIAL = table(
    (0x00, "sll - srl sra sllv - srlv srav"),
    (0x08, "jr jalr movz movn syscall break - sync"),
    (0x10, "mfhi mthi mflo mtlo dsllv - dsrlv dsrav"),
    (0x18, "mult multu div divu"),
    (0x20, "add addu sub subu and or xor nor"),
    (0x28, "mfsa mtsa slt sltu dadd daddu dsub dsubu"),
    (0x30, "tge tgeu tlt tltu teq - tne"),
    (0x38, "dsll - dsrl dsra dsll32 - dsrl32 dsra32"))
REGIMM = table(
    (0x00, "bltz bgez bltzl bgezl"),
    (0x08, "tgei tgeiu tlti tltiu teqi - tnei"),
    (0x10, "bltzal bgezal bltzall bgezall"),
    (0x18, "mtsab mtsah"))
MMI = table(
    (0x00, "madd maddu - - plzcw"),
    (0x10, "mfhi1 mthi1 mflo1 mtlo1"),
    (0x18, "mult1 multu1 div1 divu1"),
    (0x20, "madd1 maddu1"),
    (0x34, "psllh - psrlh psrah"),
    (0x3c, "psllw - psrlw psraw"))
MMI_GROUPS = {
    0x08: table(
        (0x00, "paddw psubw pcgtw pmaxw paddh psubh pcgth pmaxh"),
        (0x08, "paddb psubb pcgtb"),
        (0x10, "paddsw psubsw pextlw ppacw paddsh psubsh pextlh ppach"),
        (0x18, "paddsb psubsb pextlb ppacb - - pext5 ppac5")),
    0x28: table(
        (0x00, "- pabsw pceqw pminw padsbh pabsh pceqh pminh"),
        (0x0a, "pceqb"),
        (0x10, "padduw psubuw pextuw - padduh psubuh pextuh"),
        (0x18, "paddub psubub pextub qfsrv")),
    0x09: table(
        (0x00, "pmaddw - psllvw psrlvw pmsubw"),
        (0x08, "pmfhi pmflo pinth - pmultw pdivw pcpyld"),
        (0x10, "pmaddh phmadh pand pxor pmsubh phmsbh"),
        (0x1a, "pexeh prevh pmulth pdivbw pexew prot3w")),
    0x29: table(
        (0x00, "pmadduw - - psravw"),
        (0x08, "pmthi pmtlo pinteh - pmultuw pdivuw pcpyud"),
        (0x12, "por pnor"),
        (0x1a, "pexch pcpyh - - pexcw")),
    0x30: table((0, "pmfhl.lw pmfhl.uw pmfhl.slw pmfhl.lh pmfhl.sh")),
    0x31: {0: "pmthl.lw"},
}
COP1 = table((0, "mfc1 - cfc1 - mtc1 - ctc1"))
BC1 = table((0, "bc1f bc1t bc1fl bc1tl"))
SINGLE = table(
    (0x00, "add.s sub.s mul.s div.s sqrt.s abs.s mov.s neg.s"),
    (0x16, "rsqrt.s - adda.s suba.s mula.s - madd.s msub.s madda.s msuba.s"),
    (0x24, "cvt.w.s"),
    (0x28, "max.s min.s"),
    (0x30, "c.f.s - c.eq.s - c.lt.s - c.le.s"))

HANDLERS = {}


def handles(names):
    def register(fn):
        for name in names.split():
            HANDLERS[name] = fn
        return fn
    return register


@dataclass(frozen=True, slots=True)
class Instruction:
    word: int
    mnemonic: str
    rs: int
    rt: int
    rd: int
    sa: int
    imm: int  # signed, logical immediates use the low bits of word
    execute: object = field(repr=False)


# Check fixed fields in addition to the opcode. In S format ft, fs, fd
# occupy the same positions as rt, rd, sa respectively.
NO_RS = set("""sll srl sra dsll dsrl dsra dsll32 dsrl32 dsra32 lui
               psllh psrlh psrah psllw psrlw psraw pabsw pabsh pext5 ppac5
               pexeh prevh pexew prot3w pexch pcpyh pexcw""".split())
NO_RT = set("""blez bgtz blezl bgtzl plzcw abs.s neg.s mov.s cvt.w.s cvt.s.w""".split())
FROM_SPECIAL = set("mfhi mflo mfhi1 mflo1 mfsa pmfhi pmflo".split())
TO_SPECIAL = set("mthi mtlo mthi1 mtlo1 mtsa pmthi pmtlo pmthl.lw jr".split())
DIVIDES = set("div divu div1 divu1 pdivw pdivuw pdivbw".split())
NO_SA = (set(SPECIAL.values()) - NO_RS -
         set("syscall break sync tge tgeu tlt tltu teq tne".split())
         | (set(MMI.values()) - NO_RS)
         | set("adda.s suba.s mula.s madda.s msuba.s c.f.s c.eq.s c.lt.s c.le.s".split()))


@cache
def decode(word):
    if not 0 <= word <= WORD:
        raise Unsupported(word, "reserved")
    op = word >> 26
    rs, rt, rd, sa = (word >> shift & 31 for shift in (21, 16, 11, 6))
    fn = word & 63
    if op == 0:
        name = SPECIAL.get(fn)
    elif op == 1:
        name = REGIMM.get(rt)
    elif op == 0x1c:
        name = MMI_GROUPS[fn].get(sa) if fn in MMI_GROUPS else MMI.get(fn)
    elif op == 0x10:
        raise Unsupported(word, "COP0")
    elif op in (0x12, 0x36, 0x3e):
        raise Unsupported(word, "COP2")
    elif op == 0x11:
        if rs == 8:
            name = BC1.get(rt)
        elif rs == 16:
            name = SINGLE.get(fn)
        elif rs == 20 and fn == 0x20:
            name = "cvt.s.w"
        else:
            name = COP1.get(rs) if not (sa or fn) else None
    else:
        name = PRIMARY.get(op)
    if (not name or (rs and name in NO_RS) or (rt and name in NO_RT)
            or (sa and name in NO_SA)
            or ((rs or rt) and (name in FROM_SPECIAL or name.startswith("pmfhl.")))
            or ((rd or rt) and name in TO_SPECIAL)
            or (rd and name in DIVIDES)
            or (rt and name == "jalr") or (rd and name == "sqrt.s")
            or ((rs or rt or rd) and name == "sync")
            or (name in ("ctc1", "cfc1") and rd not in (0, 31))):
        raise Unsupported(word, "reserved")
    return Instruction(word, name, rs, rt, rd, sa, signed(word, 16), HANDLERS[name])


@dataclass(slots=True)
class Registers:
    """Fixed-width indexed writes, including writes by the caller."""
    mask: int
    _values: list = field(default_factory=lambda: [0] * 32, init=False)

    def __len__(self):
        return len(self._values)

    def __getitem__(self, index):
        return self._values[index]

    def __setitem__(self, index, value):
        if isinstance(index, slice):
            indices = range(32)[index]
            values = list(value)
            if len(indices) != len(values):
                raise ValueError("cannot resize register bank")
            for j, v in zip(indices, values):
                self[j] = v
        elif self.mask != QUAD or index not in (0, -32):
            self._values[index] = value & self.mask


# FCR31 current exceptions and their sticky copies eleven bits below.
UNDERFLOW = 1 << 14
OVERFLOW = 1 << 15
DIV_ZERO = 1 << 16
INVALID = 1 << 17
CONDITION = 1 << 23
RANGE_FLAGS = UNDERFLOW | OVERFLOW
DIV_FLAGS = DIV_ZERO | INVALID
CURRENT = RANGE_FLAGS | DIV_FLAGS
WRITABLE = CONDITION | CURRENT | (CURRENT >> 11)
FIXED = (1 << 24) | 1
FPU_ID = 0x2e00

STATE_MASK = {"pc": WORD, "hi": QUAD, "lo": QUAD, "sa": WORD,
              "acc": WORD, "fcr31": WRITABLE, "pending": WORD}


@dataclass(slots=True)
class Cpu:
    memory: object = field(compare=False, repr=False)
    pc: int = 0
    gpr: Registers = field(default_factory=lambda: Registers(QUAD))
    hi: int = 0
    lo: int = 0
    sa: int = 0
    fpr: Registers = field(default_factory=lambda: Registers(WORD))
    acc: int = 0
    fcr31: int = 0
    pending: int | None = None  # next PC after the delay slot, even if untaken

    def __setattr__(self, name, value):
        if name in STATE_MASK and value is not None:
            value &= STATE_MASK[name]
        object.__setattr__(self, name, value)

    def copy(self, memory=None):
        """Clone all CPU state. By default clones share the memory callbacks."""
        other = Cpu(self.memory if memory is None else memory, self.pc,
                    hi=self.hi, lo=self.lo, sa=self.sa, acc=self.acc,
                    fcr31=self.fcr31, pending=self.pending)
        other.gpr[:] = self.gpr[:]
        other.fpr[:] = self.fpr[:]
        return other

    def write64(self, index, value):
        self.gpr[index] = (self.gpr[index] & UPPER) | (value & DOUBLE)

    def write32(self, index, value):
        self.write64(index, signed(value, 32))

    def resume(self):
        """After Trap, skip the faulting word, honouring any pending branch."""
        self.pc = (self.pc + 4) & WORD if self.pending is None else self.pending
        self.pending = None

    def step(self):
        pc = self.pc
        if pc & 3:
            raise AddressError(pc, None, pc)
        word = self.memory.fetch(pc)
        try:
            ins = decode(word)
        except Unsupported as error:
            raise Unsupported(word, error.reason, pc) from None
        if ins.execute is branch:
            if self.pending is not None:
                raise DelaySlotError(pc, ins, "branch in delay slot")
            branch(self, ins)
        else:
            ins.execute(self, ins)
            self.resume()
        return ins


LIKELY = frozenset("beql bnel blezl bgtzl bltzl bgezl bltzall bgezall bc1fl bc1tl".split())


@handles("""j jal jr jalr beq bne beql bnel blez bgtz blezl bgtzl
            bltz bgez bltzl bgezl bltzal bgezal bltzall bgezall
            bc1f bc1t bc1fl bc1tl""")
def branch(c, i):
    n = i.mnemonic
    slot = (c.pc + 4) & WORD
    after = (slot + 4) & WORD
    target = (slot + 4 * i.imm) & WORD
    taken = True
    a = c.gpr[i.rs] & DOUBLE
    if n in ("j", "jal"):
        target = (slot & 0xf0000000) | ((i.word & 0x3ffffff) << 2)
    elif n in ("jr", "jalr"):
        target = a & WORD
    elif n.startswith("bc1"):
        condition = int(bool(c.fcr31 & CONDITION))
        c.memory.compare(c.pc, condition, 0)
        taken = condition == (i.rt & 1)
    elif n.startswith(("beq", "bne")):
        b = c.gpr[i.rt] & DOUBLE
        c.memory.compare(c.pc, a, b)
        taken = (a == b) == n.startswith("beq")
    else:
        c.memory.compare(c.pc, a, 0)
        value = signed(a, 64)
        if n.startswith("bltz"):
            taken = value < 0
        elif n.startswith("bgez"):
            taken = value >= 0
        elif n.startswith("blez"):
            taken = value <= 0
        else:
            taken = value > 0

    # The link is written even when the condition fails.
    if n == "jalr":
        c.write32(i.rd, after)
    elif n in ("jal", "bltzal", "bgezal", "bltzall", "bgezall"):
        c.write32(LINK, after)
    if not taken and n in LIKELY:
        c.pc = after
    else:
        c.pending = target if taken else after
        c.pc = slot


@handles("syscall break")
def interrupt(c, i):
    raise Trap(c.pc, i, i.mnemonic, (i.word >> 6) & 0xfffff)


@handles("sync cache pref")
def hint(c, i):
    pass


@handles("""teq tne tge tgeu tlt tltu teqi tnei tgei tgeiu tlti tltiu
            slt sltu slti sltiu movz movn""")
def comparison(c, i):
    n = i.mnemonic
    if n in ("movz", "movn"):
        test = c.gpr[i.rt] & DOUBLE
        c.memory.compare(c.pc, test, 0)
        if bool(test) == (n == "movn"):
            c.write64(i.rd, c.gpr[i.rs])
        return
    a = c.gpr[i.rs] & DOUBLE
    immediate = "i" in n
    b = (i.imm if immediate else c.gpr[i.rt]) & DOUBLE
    c.memory.compare(c.pc, a, b)
    if not n.endswith("u"):
        a, b = signed(a, 64), signed(b, 64)
    if n.startswith("slt"):
        c.write64(i.rt if immediate else i.rd, int(a < b))
    elif ((n.startswith("teq") and a == b) or (n.startswith("tne") and a != b)
          or (n.startswith("tge") and a >= b) or (n.startswith("tlt") and a < b)):
        raise Trap(c.pc, i, n, None if immediate else (i.word >> 6) & 1023)


@handles("add addu sub subu addi addiu dadd daddu dsub dsubu daddi daddiu")
def arithmetic(c, i):
    n = i.mnemonic
    size = 64 if n.startswith("d") else 32
    a = signed(c.gpr[i.rs], size)
    b = i.imm if "i" in n else signed(c.gpr[i.rt], size)
    value = a - b if "sub" in n else a + b
    result = signed(value, size)
    if not n.endswith("u") and result != value:
        raise Trap(c.pc, i, "integer overflow")
    c.write64(i.rt if "i" in n else i.rd, result)


@handles("and or xor nor andi ori xori lui")
def logic(c, i):
    n = i.mnemonic
    if n == "lui":
        c.write32(i.rt, i.imm << 16)
        return
    immediate = n.endswith("i")
    a = c.gpr[i.rs]
    b = i.word & 0xffff if immediate else c.gpr[i.rt]
    if n in ("and", "andi"):
        result = a & b
    elif n in ("or", "ori"):
        result = a | b
    elif n == "nor":
        result = ~(a | b)
    else:
        result = a ^ b
    c.write64(i.rt if immediate else i.rd, result)


@handles("""sll srl sra sllv srlv srav dsll dsrl dsra dsll32 dsrl32 dsra32
            dsllv dsrlv dsrav""")
def shift(c, i):
    n = i.mnemonic
    size = 64 if n.startswith("d") else 32
    amount = c.gpr[i.rs] & (size - 1) if n.endswith("v") else i.sa
    if n.endswith("32"):
        amount += 32
    value = c.gpr[i.rt] & ((1 << size) - 1)
    if "sll" in n:
        value <<= amount
    elif "sra" in n:
        value = signed(value, size) >> amount
    else:
        value >>= amount
    c.write64(i.rd, signed(value, size))


def divide(a, b):
    """EE word quotient and remainder, including non-trapping edge cases.

    The divide unit leaves the dividend in HI on division by zero and
    produces -1 in LO (1 for a negative signed dividend). INT_MIN / -1
    wraps to INT_MIN with remainder zero when written back as words.
    """
    if not b:
        return (1 if a < 0 else -1), a
    q = abs(a) // abs(b)
    if (a < 0) != (b < 0):
        q = -q
    return q, a - b * q


def replace_half(pair, offset, value):
    return (pair & ~(DOUBLE << offset)) | ((value & DOUBLE) << offset)


@handles("""mfhi mflo mthi mtlo mult multu madd maddu div divu
            mfhi1 mflo1 mthi1 mtlo1 mult1 multu1 madd1 maddu1 div1 divu1""")
def pipeline(c, i):
    n = i.mnemonic
    offset = 64 if n.endswith("1") else 0
    if n.startswith("mf"):
        c.write64(i.rd, (c.hi if "hi" in n else c.lo) >> offset)
        return
    if n.startswith("mt"):
        if "hi" in n:
            c.hi = replace_half(c.hi, offset, c.gpr[i.rs])
        else:
            c.lo = replace_half(c.lo, offset, c.gpr[i.rs])
        return
    a, b = c.gpr[i.rs] & WORD, c.gpr[i.rt] & WORD
    if not n.endswith(("u", "u1")):
        a, b = signed(a, 32), signed(b, 32)
    if n.startswith("div"):
        lo, hi = divide(a, b)
    else:
        lo = a * b
        if n.startswith("madd"):
            lo += ((c.hi >> offset) << 32) | ((c.lo >> offset) & WORD)
        hi = lo >> 32
        c.write32(i.rd, lo)
    c.lo = replace_half(c.lo, offset, signed(lo, 32))
    c.hi = replace_half(c.hi, offset, signed(hi, 32))


@handles("mfsa mtsa mtsab mtsah qfsrv")
def funnel(c, i):
    n = i.mnemonic
    a = c.gpr[i.rs]
    if n == "mfsa":
        c.write32(i.rd, c.sa)
    elif n == "mtsa":
        c.sa = a & WORD
    elif n == "mtsab":
        c.sa = ((a ^ i.imm) & 15) << 3
    elif n == "mtsah":
        c.sa = ((a ^ i.imm) & 7) << 4
    else:
        c.gpr[i.rd] = ((a << 128) | c.gpr[i.rt]) >> (c.sa & 127)


SIZES = {name: size for size, names in (
    (1, "lb lbu sb"), (2, "lh lhu sh"), (4, "lw lwu sw lwc1 swc1"),
    (8, "ld sd"), (16, "lq sq")) for name in names.split()}


@handles(" ".join(SIZES))
def transfer(c, i):
    n = i.mnemonic
    size = SIZES[n]
    addr = (c.gpr[i.rs] + i.imm) & WORD
    if size == 16:
        addr &= ~15
    elif addr & (size - 1):
        raise AddressError(c.pc, i, addr)
    if n.startswith("s"):
        value = c.fpr[i.rt] if n == "swc1" else c.gpr[i.rt]
        c.memory.store(addr, size, value & ((1 << (8 * size)) - 1))
    else:
        value = c.memory.load(addr, size)
        if size == 16:
            c.gpr[i.rt] = value
        elif n == "lwc1":
            c.fpr[i.rt] = value
        else:
            c.write64(i.rt, value if n.endswith("u") else signed(value, 8 * size))


@handles("lwl lwr ldl ldr swl swr sdl sdr")
def merge(c, i):
    n = i.mnemonic
    size = 4 if n[1] == "w" else 8
    addr = (c.gpr[i.rs] + i.imm) & WORD
    offset = addr & (size - 1)
    left = n.endswith("l")
    count = offset + 1 if left else size - offset
    shift = 8 * (size - count) if left else 0
    if left:
        addr -= offset
    # Touch only participating bytes. In particular, partial stores must
    # neither read nor mark untouched bytes as written in the caller's trace.
    value = c.gpr[i.rt]
    if n.startswith("s"):
        for k in range(count):
            c.memory.store(addr + k, 1, (value >> (shift + 8 * k)) & 255)
    else:
        value &= ~(((1 << (8 * count)) - 1) << shift)
        for k in range(count):
            value |= c.memory.load(addr + k, 1) << (shift + 8 * k)
        c.write64(i.rt, signed(value, 8 * size))


# Packed operations number lanes from the least significant end.
WIDTHS = {"b": 8, "h": 16, "w": 32}


def lanes(value, width, sign=False):
    mask = (1 << width) - 1
    return [signed(value >> bit, width) if sign else (value >> bit) & mask
            for bit in range(0, 128, width)]


def pack(values, width):
    mask = (1 << width) - 1
    return sum((v & mask) << (width * j) for j, v in enumerate(values))


@handles("""paddw psubw paddh psubh paddb psubb padsbh
            paddsw psubsw paddsh psubsh paddsb psubsb
            padduw psubuw padduh psubuh paddub psubub
            pcgtw pcgth pcgtb pceqw pceqh pceqb
            pmaxw pmaxh pminw pminh pabsw pabsh""")
def packed_arithmetic(c, i):
    n = i.mnemonic
    width = WIDTHS[n[-1]]
    limit = 1 << (width - 1)
    unsigned = n[-2] == "u"
    a = lanes(c.gpr[i.rs], width, not unsigned)
    b = lanes(c.gpr[i.rt], width, not unsigned)
    for j, (x, y) in enumerate(zip(a, b)):
        if n.startswith(("pcgt", "pceq", "pmin", "pmax")):
            c.memory.compare(c.pc, x & (2 * limit - 1), y & (2 * limit - 1))
        if n.startswith(("pcgt", "pceq")):
            v = -(x > y if n.startswith("pcgt") else x == y)
        elif n.startswith("pmax"):
            v = max(x, y)
        elif n.startswith("pmin"):
            v = min(x, y)
        elif n.startswith("pabs"):
            v = min(abs(y), limit - 1)
        else:
            subtract = n.startswith("psub") or (n == "padsbh" and j < 4)
            v = x - y if subtract else x + y
            if unsigned:
                v = clamp(v, 0, 2 * limit - 1)
            elif n[-2] == "s":
                v = clamp(v, -limit, limit - 1)
        a[j] = v
    c.gpr[i.rd] = pack(a, width)


@handles("psllh psrlh psrah psllw psrlw psraw psllvw psrlvw psravw")
def packed_shift(c, i):
    n = i.mnemonic
    width = WIDTHS[n[-1]]
    values = lanes(c.gpr[i.rt], width, n.startswith("psra"))
    variable = "v" in n
    if variable:
        values = values[::2]
    for j, value in enumerate(values):
        amount = (c.gpr[i.rs] >> (64 * j) if variable else i.sa) & (width - 1)
        value = value << amount if n.startswith("psll") else value >> amount
        values[j] = signed(value, 32) if variable else value
    c.gpr[i.rd] = pack(values, 64 if variable else width)


@handles("plzcw")
def leading_sign(c, i):
    # Count redundant sign bits, excluding the sign itself.
    words = lanes(c.gpr[i.rs], 32, True)
    c.write64(i.rd, pack((31 - (x if x >= 0 else ~x).bit_length()
                          for x in words[:2]), 32))


@handles("pand por pxor pnor pcpyld pcpyud")
def packed_logic(c, i):
    n = i.mnemonic
    a, b = c.gpr[i.rs], c.gpr[i.rt]
    if n == "pand":
        v = a & b
    elif n == "por":
        v = a | b
    elif n == "pxor":
        v = a ^ b
    elif n == "pnor":
        v = ~(a | b)
    elif n == "pcpyld":
        v = (a << 64) | (b & DOUBLE)
    else:
        v = (b & UPPER) | (a >> 64)
    c.gpr[i.rd] = v


PERMUTATIONS = {
    "pexeh": (2, 1, 0, 3, 6, 5, 4, 7),
    "pexch": (0, 2, 1, 3, 4, 6, 5, 7),
    "prevh": (3, 2, 1, 0, 7, 6, 5, 4),
    "pcpyh": (0, 0, 0, 0, 4, 4, 4, 4),
    "pexew": (2, 1, 0, 3),
    "pexcw": (0, 2, 1, 3),
    "prot3w": (1, 2, 0, 3),
}


@handles(" ".join(PERMUTATIONS))
def permute(c, i):
    order = PERMUTATIONS[i.mnemonic]
    width = 128 // len(order)
    b = lanes(c.gpr[i.rt], width)
    c.gpr[i.rd] = pack((b[j] for j in order), width)


@handles("pextlw pextlh pextlb pextuw pextuh pextub ppacw ppach ppacb pinth pinteh")
def interleave(c, i):
    n = i.mnemonic
    width = WIDTHS[n[-1]]
    a, b = lanes(c.gpr[i.rs], width), lanes(c.gpr[i.rt], width)
    mid = len(a) // 2
    if n.startswith("ppac"):
        values = b[::2] + a[::2]
    else:
        if n == "pinteh":
            a, b = a[::2], b[::2]
        elif n == "pinth":
            a = a[mid:]
        elif n.startswith("pextu"):
            a, b = a[mid:], b[mid:]
        else:
            a = a[:mid]
        values = (x for pair in zip(b, a) for x in pair)
    c.gpr[i.rd] = pack(values, width)


@handles("pext5 ppac5")
def pixel(c, i):
    # Five high bits of each colour byte and the alpha sign bit.
    values = lanes(c.gpr[i.rt], 32)
    for j, value in enumerate(values):
        result = 0
        for channel in range(4):
            mask = 1 if channel == 3 else 31
            packed = 5 * channel
            expanded = 31 if channel == 3 else 8 * channel + 3
            if i.mnemonic == "pext5":
                result |= ((value >> packed) & mask) << expanded
            else:
                result |= ((value >> expanded) & mask) << packed
        values[j] = result
    c.gpr[i.rd] = pack(values, 32)


def accumulator_words(c):
    # Halfword products 0,1,4,5 live in LO, the other four in HI.
    lo, hi = lanes(c.lo, 32), lanes(c.hi, 32)
    return lo[:2] + hi[:2] + lo[2:] + hi[2:]


def put_accumulator(c, words):
    c.lo = pack(words[:2] + words[4:6], 32)
    c.hi = pack(words[2:4] + words[6:], 32)


@handles("""pmthi pmtlo pmfhi pmflo pmthl.lw
            pmfhl.lw pmfhl.uw pmfhl.slw pmfhl.lh pmfhl.sh""")
def packed_move(c, i):
    n = i.mnemonic
    if n == "pmthi":
        c.hi = c.gpr[i.rs]
    elif n == "pmtlo":
        c.lo = c.gpr[i.rs]
    elif n == "pmfhi":
        c.gpr[i.rd] = c.hi
    elif n == "pmflo":
        c.gpr[i.rd] = c.lo
    else:
        words = accumulator_words(c)
        if n == "pmthl.lw":
            words[::2] = lanes(c.gpr[i.rs], 32)
            put_accumulator(c, words)
        elif n == "pmfhl.slw":
            values = []
            for j in (0, 4):
                v = signed(words[j] | (words[j + 2] << 32), 64)
                values.append(clamp(v, -SIGN, SIGN - 1))
            c.gpr[i.rd] = pack(values, 64)
        elif n.endswith("h"):
            if n == "pmfhl.sh":
                words = [clamp(signed(x, 32), -32768, 32767) for x in words]
            c.gpr[i.rd] = pack(words, 16)
        else:
            c.gpr[i.rd] = pack(words[int(n == "pmfhl.uw")::2], 32)


@handles("pmultw pmultuw pmaddw pmadduw pmsubw pdivw pdivuw")
def packed_word(c, i):
    n = i.mnemonic
    sign = not n.endswith("uw")
    a, b = lanes(c.gpr[i.rs], 32, sign), lanes(c.gpr[i.rt], 32, sign)
    products = []
    for j in (0, 2):
        offset = 32 * j
        if n.startswith("pdiv"):
            lo, hi = divide(a[j], b[j])
        else:
            product = a[j] * b[j]
            if not n.startswith("pmult"):
                prev = ((c.hi >> offset) << 32) | ((c.lo >> offset) & WORD)
                product = prev - product if n == "pmsubw" else prev + product
            products.append(product)
            lo, hi = product, product >> 32
        c.lo = replace_half(c.lo, offset, signed(lo, 32))
        c.hi = replace_half(c.hi, offset, signed(hi, 32))
    if products:
        c.gpr[i.rd] = pack(products, 64)


@handles("pmulth pmaddh pmsubh phmadh phmsbh pdivbw")
def packed_half(c, i):
    n = i.mnemonic
    if n == "pdivbw":
        divisor = signed(c.gpr[i.rt], 16)
        pairs = [divide(x, divisor) for x in lanes(c.gpr[i.rs], 32, True)]
        c.lo = pack((q for q, r in pairs), 32)
        c.hi = pack((r for q, r in pairs), 32)
        return
    a, b = lanes(c.gpr[i.rs], 16, True), lanes(c.gpr[i.rt], 16, True)
    words = [x * y for x, y in zip(a, b)]
    if n in ("pmaddh", "pmsubh"):
        for j, prev in enumerate(accumulator_words(c)):
            words[j] = prev + words[j] if n == "pmaddh" else prev - words[j]
    elif n in ("phmadh", "phmsbh"):
        for j in range(0, 8, 2):
            # Model the spare word as the odd product for addition,
            # and the complemented even product for subtraction.
            even, odd = words[j:j+2]
            if n == "phmadh":
                words[j] = odd + even
            else:
                words[j], words[j+1] = odd - even, ~even
    put_accumulator(c, words)
    c.gpr[i.rd] = pack(words[::2], 32)


BIAS = 127
FRACTION = 23
HIDDEN = 1 << FRACTION
MAX_FLOAT = SIGN - 1


def fp_parts(bits):
    """Return unsigned significand and power of two. Keep sign separately."""
    exp = (bits >> FRACTION) & 255
    if not exp:
        return 0, 0
    return HIDDEN | (bits & (HIDDEN - 1)), exp - BIAS - FRACTION


def fp_pack(sign, value, power):
    if not value:
        return sign, 0
    shift = value.bit_length() - 1 - FRACTION
    exp = power + shift + FRACTION + BIAS
    if exp > 255:
        return sign | MAX_FLOAT, OVERFLOW
    if exp < 1:
        return sign, UNDERFLOW
    mantissa = value >> shift if shift >= 0 else value << -shift
    return sign | (exp << FRACTION) | (mantissa & (HIDDEN - 1)), 0


def fp_add(a, b):
    x, px = fp_parts(a)
    y, py = fp_parts(b)
    if not x and not y:
        return a & b & SIGN, 0
    if not x:
        return b, 0
    if not y:
        return a, 0
    if px < py:
        a, b, x, y, px, py = b, a, y, x, py, px
    x <<= 1
    y = (y << 1) >> (px - py)
    value = (-x if a & SIGN else x) + (-y if b & SIGN else y)
    return fp_pack(SIGN if value < 0 else 0, abs(value), px - 1)


def fp_arithmetic(n, a, b, acc):
    """EE representation with a deterministic arithmetic model.

    Exponent zero flushes to signed zero, 255 is finite. Flush tiny results
    and clamp overflow. Model addition with one alignment guard bit and no
    sticky bit (a gap of 25 loses the smaller operand). Truncate each
    result toward zero, including the intermediate multiply in multiply-add.
    Use mathematical integer product, quotient and square root, without
    modelling circuit-specific last-bit errors. For rsqrt round only once.
    Model invalid and divide flags as persisting until a divide or root,
    and combine range flags from both stages of an accumulate.
    """
    if n.startswith(("add", "sub")):
        return fp_add(a, b ^ SIGN if n.startswith("sub") else b)
    x, px = fp_parts(a)
    y, py = fp_parts(b)
    sign = (a ^ b) & SIGN
    if n == "div.s":
        if not y:
            return sign | MAX_FLOAT, DIV_ZERO if x else INVALID
        # The quotient of two normalised significands is in (1/2, 2).
        return fp_pack(sign, (x << 24) // y, px - py - 24)
    if n in ("sqrt.s", "rsqrt.s"):
        invalid = INVALID if y and b & SIGN else 0
        if not y:
            if n == "sqrt.s":
                return b & SIGN, 0
            return sign | MAX_FLOAT, DIV_ZERO if x else INVALID
        # Make the radicand's exponent even. Shifting the numerator
        # before division retains at least 24 significant root bits.
        if py & 1:
            y <<= 1
            py -= 1
        if n == "sqrt.s":
            result, flags = fp_pack(0, isqrt(y << 48), py // 2 - 24)
        else:
            root = isqrt((x * x << 48) // y)
            result, flags = fp_pack(a & SIGN, root, px - py // 2 - 24)
        return result, flags | invalid
    product, flags = fp_pack(sign, x * y, px + py)
    if n.startswith("mul"):
        return product, flags
    result, add_flags = fp_add(acc, product ^ SIGN if n.startswith("msub") else product)
    return result, flags | add_flags


def fp_key(bits):
    magnitude = bits & MAX_FLOAT
    if magnitude < HIDDEN:
        return 0
    return -magnitude if bits & SIGN else magnitude


@handles("mfc1 mtc1 cfc1 ctc1")
def fp_move(c, i):
    n = i.mnemonic
    if n == "mfc1":
        c.write32(i.rt, c.fpr[i.rd])
    elif n == "mtc1":
        c.fpr[i.rd] = c.gpr[i.rt]
    elif n == "cfc1":
        c.write32(i.rt, FPU_ID if i.rd == 0 else c.fcr31 | FIXED)
    elif i.rd == 31:
        c.fcr31 = c.gpr[i.rt] & WRITABLE


@handles("c.eq.s c.lt.s c.le.s c.f.s")
def fp_compare(c, i):
    a, b = c.fpr[i.rd], c.fpr[i.rt]
    c.memory.compare(c.pc, a, b)
    x, y = fp_key(a), fp_key(b)
    if ((i.mnemonic == "c.eq.s" and x == y) or (i.mnemonic == "c.lt.s" and x < y)
            or (i.mnemonic == "c.le.s" and x <= y)):
        c.fcr31 |= CONDITION
    else:
        c.fcr31 &= ~CONDITION


@handles("cvt.w.s cvt.s.w mov.s abs.s neg.s max.s min.s")
def fp_simple(c, i):
    n = i.mnemonic
    a, b = c.fpr[i.rd], c.fpr[i.rt]
    if n == "cvt.w.s":
        value, power = fp_parts(a)
        value = value << power if power >= 0 else value >> -power
        result = clamp(-value if a & SIGN else value, -SIGN, SIGN - 1)
    elif n == "cvt.s.w":
        result, _ = fp_pack(a & SIGN, abs(signed(a, 32)), 0)
    elif n == "mov.s":
        result = a
    else:
        c.fcr31 &= ~RANGE_FLAGS
        if n == "abs.s":
            result = a & MAX_FLOAT
        elif n == "neg.s":
            result = a ^ SIGN
        else:
            c.memory.compare(c.pc, a, b)
            # Break zero ties in favour of +0 for max and -0 for min.
            select = max if n == "max.s" else min
            result = select(a, b, key=lambda v: (fp_key(v), -(v & SIGN)))
            if (result & MAX_FLOAT) < HIDDEN:
                result &= SIGN
    c.fpr[i.sa] = result


@handles("""add.s sub.s mul.s div.s sqrt.s rsqrt.s
            adda.s suba.s mula.s madd.s msub.s madda.s msuba.s""")
def fp_compute(c, i):
    n = i.mnemonic
    result, flags = fp_arithmetic(n, c.fpr[i.rd], c.fpr[i.rt], c.acc)
    clear = CURRENT if n in ("div.s", "sqrt.s", "rsqrt.s") else RANGE_FLAGS
    c.fcr31 = (c.fcr31 & ~clear) | flags | (flags >> 11)
    if n in ("adda.s", "suba.s", "mula.s", "madda.s", "msuba.s"):
        c.acc = result
    else:
        c.fpr[i.sa] = result


# Rabbitizer pseudoinstructions and spelling variants. Use encoding fields
# independently of decode so a wrong opcode table still shows a disagreement.
ALIASES = {
    "nop": "sll",       # shift zero by zero
    "ssnop": "sll",     # shift zero by one
    "move": {0x21: "addu", 0x25: "or", 0x2d: "daddu"},  # one operand zero
    "dmove": "daddu",   # doubleword copy
    "b": "beq",         # both registers zero
    "bal": "bgezal",    # zero is nonnegative
    "beqz": "beq",      # compare with zero
    "bnez": "bne",      # compare with zero
    "beqzl": "beql",    # likely, compare with zero
    "bnezl": "bnel",    # likely, compare with zero
    "neg": "sub",       # subtract from zero
    "negu": "subu",     # wrapping subtraction from zero
    "dneg": "dsub",     # doubleword subtraction from zero
    "dnegu": "dsubu",   # wrapping doubleword subtraction from zero
    "not": "nor",       # complement with a zero operand
    "li": {9: "addiu", 13: "ori", 25: "daddiu"},  # immediate with zero base
    "sync.p": "sync",   # pipeline stype
    "sync.l": "sync",   # load stype
    "c1": "sqrt.s",     # generic COP1 spelling, EE root takes ft (fs is zero)
}
CLASSES = ("COP0", "COP2", "reserved")


def normalise(name, word):
    if name == "c1" and (word >> 21 != (0x11 << 5 | 16) or word & 63 != 4
                         or word >> 11 & 31):
        return name
    alias = ALIASES.get(name, name)
    if isinstance(alias, dict):
        return alias.get(word >> 26 if name == "li" else word & 63, name)
    return alias


def agrees(decoded, name, word):
    if decoded == "COP0":
        return name.startswith(("bc0", "mfc0", "mtc0", "tlb")) or name in {
            "eret", "ei", "di", "mfbpc", "mtbpc", "mfps", "mtps"}
    if decoded == "COP2":
        return name.startswith(("v", "bc2", "qmtc2", "qmfc2", "cfc2", "ctc2",
                                "lqc2", "sqc2"))
    if decoded == "reserved":
        return name == ".word"
    return decoded == normalise(name, word)


def split_words(folder, addresses, pattern):
    result = {}
    for path in sorted(folder.rglob("*.s")):
        with path.open(encoding="utf-8") as lines:
            for line in lines:
                match = pattern.match(line)
                if not match:
                    continue
                pc = int(match[1], 16)
                if pc not in addresses:
                    continue  # section padding outside .text
                if pc in result:
                    raise ValueError(f"{path}: duplicate instruction at {pc:#x}")
                raw = match[0][:-2].split()[-1]
                word = int.from_bytes(bytes.fromhex(raw), "little")
                text = line[match.end():].strip()
                name = text.split()[0]
                if name == ".word":
                    # Rabbitizer annotates unprintable instructions (including
                    # cvt.w.s). A nonzero bit mask marks invalid fixed fields.
                    parts = text.split("#")
                    if len(parts) >= 3 and parts[2].split()[0] == "00000000":
                        name = parts[1].split()[0]
                result[pc] = word, name
    return result


@dataclass
class Survey:
    decoded: int = 0
    problems: list = field(default_factory=list)
    words: Counter = field(default_factory=Counter)
    functions: Counter = field(default_factory=Counter)
    details: list = field(default_factory=list)

    def totals(self):
        parts = [f"{self.decoded} decoded", f"{len(self.problems)} disagreements"]
        for region in ("game_code", "other"):
            counts = [f"{kind} {self.words[region, kind]}/{self.functions[region, kind]}"
                      for kind in CLASSES]
            parts.append(f"{region} (words/functions) " + ", ".join(counts))
        return " | ".join(parts)


def survey(data, base, records, game, assembly):
    result = Survey()
    for record in records:
        start = record.address
        region = "game_code" if start in game else "other"
        found = Counter()
        for pc in range(start, start + record.size, 4):
            word, = struct.unpack_from("<I", data, pc - base)
            try:
                name = decode(word).mnemonic
                result.decoded += 1
            except Unsupported as error:
                name = error.reason
                found[name] += 1
            if pc not in assembly:
                result.problems.append(f"{pc:#x}: missing assembly")
                continue
            raw, other = assembly[pc]
            if raw != word or not agrees(name, other, word):
                result.problems.append(f"{pc:#x}: {word:#010x} {name} vs {raw:#010x} {other}")
        for kind, count in found.items():
            result.words[region, kind] += count
            result.functions[region, kind] += 1
        counts = " ".join(f"{kind}={found[kind]}" for kind in CLASSES)
        result.details.append(f"{start:#010x} {region} {record.size // 4} words {counts}")
    return result


def main(argv=None):
    import hash_functions as hf

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--survey", action="store_true", required=True)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args(argv)
    try:
        elf, _ = hf.original_elf()
        text = elf.section(".text")
        records = list(hf.load_manifest().values())
        addresses = range(text.address, text.address + text.size)
        hf.validate(records, addresses.start, addresses.stop)
        with (hf.CONFIG / "regions.toml").open("rb") as f:
            region = tomllib.load(f)["game_code"]
        game = range(region["start"], region["end"])
        result = survey(text.data, text.address, records, game,
                        split_words(hf.ROOT / "asm", addresses, hf.INSTRUCTION))
        if args.verbose:
            path = hf.ROOT / "build/r5900/survey.txt"
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("\n".join(result.details) + "\n", encoding="utf-8")
    except (OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1
    for problem in result.problems:
        print(problem)
    print(result.totals())
    return int(bool(result.problems))


if __name__ == "__main__":
    sys.exit(main())
