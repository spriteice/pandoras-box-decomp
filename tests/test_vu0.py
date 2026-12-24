"""Hand-encoded VU0 macro instructions. Expected values are worked out from the VU's rules."""
import struct
import unittest

from tests.test_r5900 import Machine, Memory, immediate, special

import r5900 as ee
import vu0

X, Y, Z, W = 8, 4, 2, 1
XYZ, ALL = 14, 15
MAXIMUM = 0x7fffffff
SIGN = 1 << 31
DENORMAL = 1
VI_STATUS, VI_MAC, VI_CLIP, VI_R, VI_I, VI_Q = 16, 17, 18, 20, 21, 22
VPU_STAT = 29


def cop2(rs, rt=0, rd=0, sa=0, fn=0):
    return 18 << 26 | special(fn, rs, rt, rd, sa)


def vector(fn, mask=ALL, ft=2, fs=1, fd=3):
    return cop2(16 | mask, ft, fs, fd, fn)


def extended(index, mask=ALL, ft=2, fs=1):
    """The second table: its index is split between the fd field and the function."""
    return cop2(16 | mask, ft, fs, index >> 2, 0x3c | index & 3)


def fdiv(index, fsf=0, ftf=0, ft=2, fs=1):
    return extended(index, ftf << 2 | fsf, ft, fs)


def f(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


def quad(*values):
    """Four lanes, x first. Python floats become their bits."""
    return sum((f(v) if isinstance(v, float) else v & 0xffffffff) << 32 * k
               for k, v in enumerate(values))


VNOP, VWAITQ = extended(0x2f, 0, 0, 0), extended(0x3b, 0, 0, 0)
A, B = (1.5, -2.0, 3.0, 0.5), (2.0, 4.0, -0.5, 8.0)
ACC, OLD = (10.0, 20.0, 30.0, 40.0), (5.0, 6.0, 7.0, 9.0)
Q_VALUE, I_VALUE = 2.0, -4.0

# First function code of the four broadcast forms, then the codes that take
# Q, I and a whole vector. Those that write ACC are in the second table.
TO_REGISTER = {"add": (0x00, 0x20, 0x22, 0x28), "sub": (0x04, 0x24, 0x26, 0x2c),
               "madd": (0x08, 0x21, 0x23, 0x29), "msub": (0x0c, 0x25, 0x27, 0x2d),
               "max": (0x10, None, 0x1d, 0x2b), "mini": (0x14, None, 0x1f, 0x2f),
               "mul": (0x18, 0x1c, 0x1e, 0x2a)}
TO_ACC = {"add": (0x00, 0x20, 0x22, 0x28), "sub": (0x04, 0x24, 0x26, 0x2c),
          "madd": (0x08, 0x21, 0x23, 0x29), "msub": (0x0c, 0x25, 0x27, 0x2d),
          "mul": (0x18, 0x1c, 0x1e, 0x2a)}
RESULT = {"add": lambda a, b, acc: a + b, "sub": lambda a, b, acc: a - b,
          "mul": lambda a, b, acc: a * b, "madd": lambda a, b, acc: acc + a * b,
          "msub": lambda a, b, acc: acc - a * b,
          "max": lambda a, b, acc: max(a, b), "mini": lambda a, b, acc: min(a, b)}


class VectorMemory(Memory):
    def __init__(self):
        super().__init__()
        self.local = {}
        self.hardware = {}
        self.accesses = []

    def vector_load(self, offset, size):
        return int.from_bytes(bytes(self.local.get(offset + k, 0) for k in range(size)), "little")

    def vector_store(self, offset, size, value):
        for k, byte in enumerate(value.to_bytes(size, "little")):
            self.local[offset + k] = byte

    def control(self, index, value=None):
        self.accesses.append((index, value))
        if value is None:
            return self.hardware.get(index, 0)
        self.hardware[index] = value


class Vectors(Machine):
    def setUp(self):
        super().setUp()
        self.mem = VectorMemory()
        self.c = ee.Cpu(self.mem)
        self.r = self.c.gpr
        self.v = self.c.vu

    def run_all(self, *code):
        for word in code:
            self.step(word)

    def named(self, word, name):
        self.assertEqual(self.step(word).mnemonic, name)


class Arithmetic(Vectors):
    def forms(self):
        for codes, encode, suffix in ((TO_REGISTER, vector, ""), (TO_ACC, extended, "a")):
            for op, (broadcast, q, i, whole) in codes.items():
                sources = [("xyzw"[k], broadcast + k, [B[k]] * 4) for k in range(4)]
                sources += [("q", q, [Q_VALUE] * 4), ("i", i, [I_VALUE] * 4), ("", whole, B)]
                for source, code, second in sources:
                    if code is not None:
                        ft = 0 if source in ("q", "i") else 2
                        yield f"v{op}{suffix}{source}", op, encode, code, ft, second, bool(suffix)

    def test_every_form_and_mask(self):
        count = 0
        for name, op, encode, code, ft, second, to_acc in self.forms():
            count += 1
            wanted = [RESULT[op](*operands) for operands in zip(A, second, ACC)]
            for mask in (ALL, X, Y | W):
                with self.subTest(name=name, mask=mask):
                    self.v.vf[1], self.v.vf[2], self.v.vf[3] = quad(*A), quad(*B), quad(*OLD)
                    self.v.acc = quad(*ACC)
                    self.v.q, self.v.i = f(Q_VALUE), f(I_VALUE)
                    before = ACC if to_acc else OLD
                    expected = quad(*(w if mask & 8 >> k else old
                                      for k, (w, old) in enumerate(zip(wanted, before))))
                    self.named(encode(code, mask, ft), name)
                    self.assertEqual(self.v.acc if to_acc else self.v.vf[3], expected)
                    self.assertEqual(self.v.vf[3] if to_acc else self.v.acc,
                                     quad(*(OLD if to_acc else ACC)))
        self.assertEqual(count, 82)

    def test_outer_product(self):
        a, b = (1.0, 2.0, 3.0, 9.0), (4.0, 6.0, 5.0, 9.0)
        self.v.vf[1], self.v.vf[2], self.v.vf[3] = quad(*a), quad(*b), quad(*OLD)
        self.v.acc = quad(*ACC)
        self.named(extended(0x2e, XYZ), "vopmula")
        self.assertEqual(self.v.acc, quad(2.0 * 5, 3.0 * 4, 1.0 * 6, ACC[3]))
        self.named(vector(0x2e, XYZ, ft=1, fs=2), "vopmsub")
        self.assertEqual(self.v.vf[3], quad(-8.0, 7.0, -2.0, OLD[3]))

    def test_mac_flags_by_lane(self):
        # Zero, negative, underflow to -0, overflow.
        self.v.vf[1] = quad(0.0, 3.0, 0x80800000, 0x7f000000)
        self.v.vf[2] = quad(1.0, -1.0, 0.5, 0x7f000000)
        self.step(vector(0x2a))
        self.assertEqual(self.v.vf[3], quad(0, -3.0, SIGN, MAXIMUM))
        zero, sign, under, over = X | Z, (Y | Z) << 4, Z << 8, W << 12
        self.assertEqual(self.v.mac, zero | sign | under | over)
        self.assertEqual(self.v.status, 0b1111 << 6 | 0b1111)
        # Lanes outside the mask clear their flags. The sticky ones stay.
        self.step(vector(0x2a, Y))
        self.assertEqual((self.v.mac, self.v.status), (Y << 4, 0b1111 << 6 | 0b0010))

    def test_product_range_in_accumulation(self):
        tiny, huge = 0x00800000, 0x7f000000
        for code, acc, a, b, result, mac, status in (
                # An underflow leaves the accumulator and shows only as sticky.
                (0x29, 1.0, tiny, 0.5, f(1.0), 0, 1 << 8),
                (0x2d, 1.0, tiny, 0.5, f(1.0), 0, 1 << 8),
                # An overflow decides the result, whatever the accumulator.
                (0x29, -1.0, huge, 4.0, MAXIMUM, X << 12, 1 << 9 | 1 << 3),
                (0x2d, SIGN | MAXIMUM, huge, -8.0, MAXIMUM, X << 12, 1 << 9 | 1 << 3),
                (0x2d, 1.0, huge, 4.0, SIGN | MAXIMUM, X << 12 | X << 4, 0b1010 << 6 | 0b1010)):
            with self.subTest(code=code, result=result):
                self.v.vf[1], self.v.vf[2] = quad(a, 0, 0, 0), quad(b, 0, 0, 0)
                self.v.acc, self.v.status = quad(acc, 0, 0, 0), 0
                self.step(vector(code, X))
                self.assertEqual((self.v.vf[3] & 0xffffffff, self.v.mac, self.v.status),
                                 (result, mac, status))

    def test_denormals_are_zero_and_results_truncate(self):
        self.v.vf[1] = quad(DENORMAL, 1.0, 0x3f800001, 0x3f800001)
        self.v.vf[2] = quad(1.0, 0x33ffffff, 0x3f800001, SIGN | DENORMAL)
        self.step(vector(0x28))
        self.assertEqual(self.v.vf[3], quad(1.0, 1.0, 0x40000001, 0x3f800001))
        self.step(vector(0x2a, Z))
        self.assertEqual(self.v.vf[3] >> 64 & 0xffffffff, 0x3f800002)

    def test_limits_copy_bits_and_keep_flags(self):
        self.v.vf[1] = quad(DENORMAL, 0, -1.0, SIGN | DENORMAL)
        self.v.vf[2] = quad(0, SIGN, -2.0, SIGN)
        self.v.mac = self.v.status = 5
        self.step(vector(0x2b))
        self.assertEqual(self.v.vf[3], quad(DENORMAL, 0, -1.0, SIGN))
        self.step(vector(0x2f))
        self.assertEqual(self.v.vf[3], quad(0, SIGN, -2.0, SIGN | DENORMAL))
        self.assertEqual((self.v.mac, self.v.status), (5, 5))
        self.assertIn((4, f(-1.0), f(-2.0)), self.mem.comparisons)


class Conversions(Vectors):
    def test_copies(self):
        self.v.vf[1], self.v.vf[2] = quad(-1.0, 2.0, SIGN | DENORMAL, 4.0), quad(*OLD)
        self.named(extended(0x1d, X | Z), "vabs")
        self.assertEqual(self.v.vf[2], quad(1.0, OLD[1], DENORMAL, OLD[3]))
        self.named(extended(0x30, Y), "vmove")
        self.assertEqual(self.v.vf[2], quad(1.0, 2.0, DENORMAL, OLD[3]))
        self.named(extended(0x31), "vmr32")
        self.assertEqual(self.v.vf[2], quad(2.0, SIGN | DENORMAL, 4.0, -1.0))
        self.v.vf[2] = quad(*OLD)
        self.step(extended(0x31, W))
        self.assertEqual(self.v.vf[2], quad(*OLD[:3], -1.0))

    def test_fixed_point(self):
        for k, bits in enumerate((0, 4, 12, 15)):
            scale = 1 << bits
            self.v.vf[1] = quad(-3 * scale, scale // 2, 0x7fffffff, SIGN)
            self.named(extended(0x10 + k), f"vitof{bits}")
            # 2**31 - 1 needs 31 bits, so it truncates to 24.
            self.assertEqual(self.v.vf[2], quad(-3.0, 0.5 if bits else 0, 0x4effffff - (bits << 23),
                                                -float(2 ** (31 - bits))))
            self.v.vf[1] = quad(-3.75, 0.5, 4e9, -4e9)
            self.named(extended(0x14 + k), f"vftoi{bits}")
            self.assertEqual(self.v.vf[2], quad(-3 if not bits else -15 * scale // 4, scale // 2,
                                                0x7fffffff, SIGN))

    def test_clip_shifts_four_judgements(self):
        self.v.vf[1], self.v.vf[2] = quad(3.0, -3.0, 2.0, 9.0), quad(0, 0, 0, -2.0)
        self.v.clip = 0xffffff
        self.named(extended(0x1f, XYZ), "vclipw")
        self.assertEqual(self.v.clip, 0xffffc0 | 0b001001)
        self.v.vf[1] = quad(-2.0, 2.5, -2.5, 0)
        self.step(extended(0x1f, XYZ))
        self.assertEqual(self.v.clip, 0xfff000 | 0b001001 << 6 | 0b100100)
        self.assertIn((0, f(3.0), f(-2.0)), self.mem.comparisons)


class Division(Vectors):
    def test_quotients_roots_and_flags(self):
        invalid, by_zero = 1 << 4, 1 << 5
        self.v.vf[1] = quad(6.0, 0.0, -1.0, 8.0)
        self.v.vf[2] = quad(0.0, 1.5, 4.0, -16.0)
        for index, name, fsf, ftf, result, flags in (
                (0x38, "vdiv", 0, 1, f(4.0), 0), (0x38, "vdiv", 2, 0, SIGN | MAXIMUM, by_zero),
                (0x38, "vdiv", 1, 0, MAXIMUM, invalid), (0x39, "vsqrt", 0, 2, f(2.0), 0),
                (0x39, "vsqrt", 0, 3, f(4.0), invalid), (0x3a, "vrsqrt", 3, 2, f(4.0), 0),
                (0x3a, "vrsqrt", 3, 3, f(2.0), invalid), (0x3a, "vrsqrt", 0, 0, MAXIMUM, by_zero)):
            with self.subTest(name=name, fsf=fsf, ftf=ftf):
                self.v.status = 0b1111 | invalid | by_zero
                self.named(fdiv(index, fsf, ftf, fs=0 if name == "vsqrt" else 1), name)
                self.assertEqual((self.v.q, self.v.status), (result, 0b1111 | flags | flags << 6))

    def test_q_and_flags_arrive_late(self):
        self.v.vf[1] = self.v.vf[2] = quad(1.0, 1.0, 1.0, 1.0)
        flags = {VI_STATUS: "flags", VI_MAC: "flags"}
        for make, reads, cycles in (
                (fdiv(0x38), {VI_Q: "Q", VI_STATUS: "flags"}, 7),
                (fdiv(0x39, fs=0), {VI_Q: "Q", VI_STATUS: "flags"}, 7),
                (fdiv(0x3a), {VI_Q: "Q", VI_STATUS: "flags"}, 13),
                (vector(0x28), flags, 4), (extended(0x28), flags, 4),
                (extended(0x1f, XYZ), {VI_CLIP: "flags"}, 4)):
            for index, what in reads.items():
                read = cop2(2, 5, index)
                with self.subTest(make=make, index=index):
                    self.run_all(make, *[VNOP] * (cycles - 2))
                    with self.assertRaisesRegex(ee.Unmodelled, f"{what} read 1 cycles"):
                        self.step(read)
                    self.run_all(make, *[0] * (cycles - 1), read)
        # Every arithmetic form with Q waits for it. vwaitq settles both.
        self.step(fdiv(0x38))
        with self.assertRaises(ee.Unmodelled):
            self.step(vector(0x20, ft=0))
        self.named(VWAITQ, "vwaitq")
        self.run_all(vector(0x20, ft=0), VNOP, VNOP, VNOP, cop2(2, 5, VI_STATUS))

    def test_second_division_waits_for_the_first(self):
        self.v.vf[1] = self.v.vf[2] = quad(1.0, 1.0, 1.0, 1.0)
        self.run_all(fdiv(0x3a), fdiv(0x38), *[VNOP] * 17)
        with self.assertRaisesRegex(ee.Unmodelled, "Q read 1 cycles"):
            self.step(cop2(2, 5, VI_Q))
        self.run_all(VNOP, cop2(2, 5, VI_Q))


class Moves(Vectors):
    def test_quadwords(self):
        value = quad(1, 2, 3, 4)
        self.r[4] = 0x100f
        self.mem.store(0x1010, 16, value)
        self.named(immediate(54, 16, 4, 5), "lqc2")
        self.assertEqual(self.v.vf[5], value)
        self.named(immediate(62, -16, 4, 5), "sqc2")
        self.assertEqual(self.mem.load(0xff0, 16), value)
        for bit in (0, 1):
            self.named(cop2(1, 6, 5, fn=bit), "qmfc2")
            self.assertEqual(self.r[6], value)
            self.r[6] = value >> 32
            self.named(cop2(5, 6, 7, fn=bit), "qmtc2")
            self.assertEqual(self.v.vf[7], value >> 32)

    def test_constant_registers(self):
        self.r[6] = -1
        self.run_all(cop2(5, 6, 0), cop2(6, 6, 0), cop2(1, 7, 0), cop2(2, 8, 0))
        self.assertEqual(self.r[7], quad(0, 0, 0, 1.0))
        self.assertEqual(self.r[8], 0)

    def test_control_registers(self):
        self.v.status, self.v.mac = 0b111111, 0x1234
        self.r[6] = 37 << 64 | 0xffffffff
        for index, expected in ((3, 0xffff), (VI_STATUS, 0xfff), (VI_MAC, 0x1234),
                                (VI_CLIP, 0xffffff), (VI_R, 0x7fffff), (VI_I, -1), (VI_Q, -1)):
            with self.subTest(index=index):
                self.named(cop2(6, 6, index), "ctc2")
                self.r[7] = 37 << 64
                self.named(cop2(2, 7, index), "cfc2")
                self.assertEqual(self.r[7], 37 << 64 | expected & ee.DOUBLE)
        self.assertEqual(self.mem.accesses, [])
        self.step(cop2(6, 0, VI_STATUS))
        self.assertEqual(self.v.status, 0b111111)

    def test_hardware_registers_reach_the_caller(self):
        self.r[6] = 0x80000005
        for index in (26, 27, 28, VPU_STAT, 31):
            self.run_all(cop2(6, 6, index), cop2(2, 7, index))
            self.assertEqual(self.mem.accesses, [(index, 0x80000005), (index, None)])
            self.assertEqual(self.r[7], 0xffffffff80000005)
            self.mem.accesses.clear()

    def test_branches_on_vu1(self):
        for rt, name, when, likely in ((0, "bc2f", 0, 0), (1, "bc2t", 1, 0),
                                       (2, "bc2fl", 0, 1), (3, "bc2tl", 1, 1)):
            for busy in (0, 1):
                self.c.pc, self.mem.hardware[VPU_STAT] = 0, 0xfeff | busy << 8
                self.named(cop2(8, rt, fn=4), name)
                taken = busy == when
                self.assertEqual((self.c.pc, self.c.pending),
                                 (4, 20) if taken else (8, None) if likely else (4, 8))
                self.assertEqual(self.mem.comparisons[-1], (0, busy, 0))
                self.c.pending = None


class Integers(Vectors):
    def test_arithmetic_wraps(self):
        self.v.vi[1], self.v.vi[2] = 0xfff0, 0x0021
        for code, name, expected in ((0x30, "viadd", 0x0011), (0x31, "visub", 0xffcf),
                                     (0x34, "viand", 0x0020), (0x35, "vior", 0xfff1)):
            self.named(cop2(16, 2, 1, 3, code), name)
            self.assertEqual(self.v.vi[3], expected)
        self.named(cop2(16, 4, 2, 0b11110, 0x32), "viaddi")
        self.assertEqual(self.v.vi[4], 0x001f)
        self.step(cop2(16, 2, 1, 0, 0x30))
        self.assertEqual(self.v.vi[0], 0)

    def test_crossing_moves(self):
        self.v.vf[1], self.v.vf[2] = quad(1, 2, 0x18000, 4), quad(*OLD)
        self.named(extended(0x3c, 2, 3), "vmtir")
        self.assertEqual(self.v.vi[3], 0x8000)
        self.named(extended(0x3d, X | W, 2, 3), "vmfir")
        self.assertEqual(self.v.vf[2], quad(0xffff8000, OLD[1], OLD[2], 0xffff8000))

    def test_stepped_transfers(self):
        first, second = quad(1, 2, 3, 4), quad(5, 6, 7, 8)
        self.mem.vector_store(0x20, 16, first)
        self.v.vf[2], self.v.vi[1] = second, 2
        self.named(extended(0x34, X | Z), "vlqi")
        self.assertEqual((self.v.vf[2], self.v.vi[1]), (quad(1, 6, 3, 8), 3))
        self.named(extended(0x36), "vlqd")
        self.assertEqual((self.v.vf[2], self.v.vi[1]), (first, 2))
        self.v.vf[1], self.v.vi[2] = second, 2
        self.named(extended(0x37, Y), "vsqd")
        self.assertEqual((self.mem.vector_load(0x10, 16), self.v.vi[2]), (quad(0, 6, 0, 0), 1))
        self.named(extended(0x35), "vsqi")
        self.assertEqual((self.mem.vector_load(0x10, 16), self.v.vi[2]), (second, 2))

    def test_integer_transfers(self):
        self.v.vi[1], self.v.vi[2] = 0x103, 0xabcd  # wraps to quadword 3
        self.named(extended(0x3f, Y | W), "viswr")
        self.assertEqual(self.mem.vector_load(0x30, 16), quad(0, 0xabcd, 0, 0xabcd))
        self.mem.vector_store(0x38, 4, 0x54321)
        self.named(extended(0x3e, Z), "vilwr")
        self.assertEqual(self.v.vi[2], 0x4321)

    def test_vu1_window_is_not_modelled(self):
        self.v.vi[1] = self.v.vi[2] = 0x400
        for index in (0x34, 0x35, 0x3e, 0x3f):
            with self.assertRaisesRegex(ee.Unmodelled, "VU1"):
                self.step(extended(index, X))
        self.assertEqual(self.v.vi[1], 0x400)

    def test_random(self):
        self.v.vf[1], self.v.vf[2] = quad(0, 0xffc00010, 0, 0), quad(*OLD)
        self.named(extended(0x42, 1, 0), "vrinit")
        self.assertEqual(self.v.r, 0x400010)
        self.named(extended(0x41, X, 2, 0), "vrget")
        self.assertEqual(self.v.vf[2], quad(0x3fc00010, *OLD[1:]))
        # Bits 4 and 22 are both set, so a zero comes in.
        self.named(extended(0x40, Y, 2, 0), "vrnext")
        self.assertEqual(self.v.vf[2], quad(0x3fc00010, 0x3f800020, *OLD[2:]))
        self.v.r = 0x10
        self.step(extended(0x40, 0, 2, 0))
        self.assertEqual(self.v.r, 0x21)
        self.named(extended(0x43, 1, 0), "vrxor")
        self.assertEqual(self.v.r, 0x400031)


class Encoding(Vectors):
    def test_refused(self):
        high = 16
        for kind, encodings in (
                ("COP2", [cop2(16, fn=0x38), cop2(16, rd=27, fn=0x39)]),
                ("reserved",
                 [cop2(rs) for rs in (0, 3, 4, 7, 9, 15)] + [cop2(8, 4)]
                 + [vector(fn) for fn in (0x33, 0x36, 0x37, 0x3a, 0x3b)]
                 + [extended(index) for index in (0x2b, 0x32, 0x33, 0x44, 0x7f)]
                 # A field that must be zero, or an integer register over 15.
                 + [vector(fn) for fn in (0x1c, 0x1d, 0x1e, 0x1f, *range(0x20, 0x28))]
                 + [extended(index) for index in (0x1c, 0x1e, *range(0x20, 0x28))]
                 + [cop2(16, high, 0, 0, 0x30), cop2(16, 0, high, 0, 0x31),
                    cop2(16, 0, 0, high, 0x34), cop2(17, 0, 0, 0, 0x35), cop2(16, high, 0, 0, 0x32)]
                 + [extended(0x2f, 0, 1, 0), extended(0x3b, 1, 0, 0), extended(0x39, 0, 2, 1),
                    extended(0x3c, 4), extended(0x3c, 0, high), extended(0x3d, X, 2, high)]
                 + [extended(0x34, X, 2, high), extended(0x35, X, high), extended(0x3e, X, high),
                    extended(0x40, X, 2, 1), extended(0x42, 0, 1), extended(0x43, 4, 0)]
                 # Fixed or single lanes.
                 + [extended(0x1f), extended(0x2e), vector(0x2e, X), extended(0x3e, X | Y)]
                 + [cop2(1, 2, 3, fn=2), cop2(2, 2, 19), cop2(6, 2, 23), cop2(6, 2, 30)])):
            for word in encodings:
                with self.subTest(kind=kind, word=hex(word)):
                    with self.assertRaises(ee.Unsupported) as caught:
                        self.step(word)
                    self.assertEqual(caught.exception.reason, kind)

    def test_vmini_keeps_its_second_operand(self):
        # Its name ends like the forms that read I, whose ft field must be zero.
        self.assertEqual(ee.decode(vector(0x2f)).mnemonic, "vmini")

    def test_spelling_matches_a_disassembler(self):
        for name, word in (("vaddx.xyz", vector(0, XYZ)), ("vmula.w", extended(0x2a, W)),
                           ("vdiv", fdiv(0x38, 1, 2)), ("vnop", VNOP), ("vadd", vector(0x28, 0)),
                           ("qmfc2.i", cop2(1, fn=1)), ("ctc2.ni", cop2(6)), ("bc2tl", cop2(8, 3)),
                           ("lqc2", immediate(54, 0))):
            decoded = ee.decode(word).mnemonic
            self.assertTrue(ee.agrees(decoded, name, word), name)
            self.assertFalse(ee.agrees(decoded, name + "x", word))
        self.assertTrue(ee.agrees("COP2", "vcallms", 0))
        self.assertFalse(ee.agrees("COP2", "vadd.x", 0))

    def test_state_copies(self):
        self.v.vf[1] = self.v.vf[2] = quad(1.0, 2.0, 3.0, 4.0)
        self.v.vi[3], self.v.r, self.v.i = 7, 8, 9
        self.run_all(vector(0x28), extended(0x2a), extended(0x1f, XYZ), fdiv(0x38))
        other = self.c.copy()
        self.assertEqual(other, self.c)
        with self.assertRaises(ee.Unmodelled):
            vu0.settled(other, None, VI_Q, "Q")
        for bank in (other.vu.vf, other.vu.vi):
            bank[4] = 1
            self.assertNotEqual(other, self.c)
            bank[4] = 0
        for name in ("acc", "q", "i", "r", "status", "mac", "clip"):
            old = getattr(other.vu, name)
            setattr(other.vu, name, old ^ 1)
            self.assertNotEqual(other, self.c)
            setattr(other.vu, name, old)
        self.assertEqual(other, self.c)


if __name__ == "__main__":
    unittest.main()
