"""Integer helpers, faults, register banks and the float model of the EE cores.

The FPU and VU0 share one floating-point format and its arithmetic. See
fp_arithmetic for the model. Nothing here knows about instructions' encodings.
"""
from dataclasses import dataclass, field
from math import isqrt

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


class Unmodelled(Fault):
    """This run's result depends on timing or hardware outside the model."""


# Each row is indexed by the indicated field. Dashes are holes, including
# opcode slots that only exist on other MIPS processors.
def table(*rows):
    return {start + i: name for start, row in rows
            for i, name in enumerate(row.split()) if name != "-"}


@dataclass(slots=True)
class Registers:
    """Fixed-width indexed writes, including writes by the caller."""
    mask: int
    fixed: int | None = None  # what register zero always reads as, if anything
    size: int = 32
    _values: list = field(default_factory=list, init=False)

    def __post_init__(self):
        self._values = [0] * self.size
        if self.fixed is not None:
            self._values[0] = self.fixed

    def __len__(self):
        return len(self._values)

    def __getitem__(self, index):
        return self._values[index]

    def __setitem__(self, index, value):
        if isinstance(index, slice):
            indices = range(self.size)[index]
            values = list(value)
            if len(indices) != len(values):
                raise ValueError("cannot resize register bank")
            for j, v in zip(indices, values):
                self[j] = v
        elif self.fixed is None or index not in (0, -self.size):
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


def fp_integer(bits, scale=0):
    """Multiply by 2**scale, truncate toward zero and saturate to a signed word."""
    value, power = fp_parts(bits)
    power += scale
    value = value << power if power >= 0 else value >> -power
    return clamp(-value if bits & SIGN else value, -SIGN, SIGN - 1) & WORD


def fp_key(bits):
    magnitude = bits & MAX_FLOAT
    if magnitude < HIDDEN:
        return 0
    return -magnitude if bits & SIGN else magnitude
