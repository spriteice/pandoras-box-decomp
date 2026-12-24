"""Hand-encoded EE instructions. No compiler, game data or assembler required."""
from contextlib import redirect_stdout
from dataclasses import FrozenInstanceError
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tools import hash_functions as hf

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import r5900 as ee


def special(fn, rs=1, rt=2, rd=3, sa=0):
    return (rs << 21) | (rt << 16) | (rd << 11) | (sa << 6) | fn


def immediate(op, imm, rs=1, rt=2):
    return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xffff)


def jump(op, target):
    return op << 26 | target >> 2


def mmi(fn, sub=0, rs=1, rt=2, rd=3):
    return (28 << 26) | special(fn, rs, rt, rd, sub)


def fp(fn, fs=1, ft=2, fd=3, fmt=16):
    return (17 << 26) | special(fn, fmt, ft, fs, fd)


def words(*values):
    return int.from_bytes(b"".join((v & 0xffffffff).to_bytes(4, "little")
                                   for v in values), "little")


def halves(*values):
    return int.from_bytes(b"".join((v & 65535).to_bytes(2, "little")
                                   for v in values), "little")


CALL_MICROPROGRAM = immediate(18, 0x38, 16, 0)
D = (1 << 64) - 1
Q = (1 << 128) - 1
TAG = 37 << 64


class Memory:
    def __init__(self):
        self.code = {}
        self.data = {}
        self.comparisons = []

    def fetch(self, pc):
        return self.code[pc]

    def load(self, address, size):
        return int.from_bytes(bytes(self.data[address + k] for k in range(size)), "little")

    def store(self, address, size, value):
        for k, byte in enumerate(value.to_bytes(size, "little")):
            self.data[address + k] = byte

    def compare(self, pc, a, b):
        self.comparisons.append((pc, a, b))


class Machine(unittest.TestCase):
    def setUp(self):
        self.mem = Memory()
        self.c = ee.Cpu(self.mem)
        self.r = self.c.gpr
        self.f = self.c.fpr

    def step(self, word):
        self.mem.code[self.c.pc] = word
        return self.c.step()

    def result(self, word, a, b, expected):
        self.r[1], self.r[2], self.r[3] = a, b, TAG
        ins = self.step(word)
        self.assertEqual(self.r[3], expected, ins.mnemonic)


class Decoder(Machine):
    def test_fields_frozen_and_cached(self):
        word = immediate(9, -17)
        ins = ee.decode(word)
        self.assertEqual((ins.mnemonic, ins.rs, ins.rt, ins.imm), ("addiu", 1, 2, -17))
        self.assertIs(ins, ee.decode(word))
        with self.assertRaises(FrozenInstanceError):
            ins.imm = 7

    def test_refused_classes(self):
        self.c.pc = 8
        for kind, encodings in [
            ("COP0", [16 << 26, immediate(16, 24, 16, 0)]),
            ("COP2", [CALL_MICROPROGRAM]),
            ("reserved", [op << 26 for op in (48, 52, 56, 60)]
             + [special(fn) for fn in (28, 29, 30, 31)]
             + [special(0), special(33, sa=3), special(8, rd=0), special(26),
                special(16, rs=0), special(15), immediate(6, 1), immediate(15, 1),
                immediate(1, 1, rt=4), mmi(8, 11), mmi(49, 1), mmi(48, 5),
                fp(63), fp(0, fmt=17), fp(4), fp(48), fp(0, fmt=2),
                fp(0, fmt=2, fd=0), -1, 1 << 32])]:
            for word in encodings:
                with self.subTest(kind=kind, word=word), self.assertRaises(ee.Unsupported) as cm:
                    self.step(word)
                self.assertEqual((cm.exception.pc, cm.exception.word, cm.exception.reason),
                                 (8, word, kind))

    def test_state_widths(self):
        self.r[:] = [-1] * 32
        self.f[:] = [-1] * 32
        self.assertEqual(self.r[:], [0] + [Q] * 31)
        self.assertEqual(self.f[:], [0xffffffff] * 32)
        self.assertEqual(len(self.r), 32)
        with self.assertRaises(ValueError):
            self.r[:] = [1]
        self.c.pc = self.c.acc = self.c.hi = self.c.lo = -1
        self.assertEqual((self.c.pc, self.c.acc), (0xffffffff, 0xffffffff))
        self.assertEqual((self.c.hi, self.c.lo), (Q, Q))
        self.c.pc = 0
        self.step(special(41, rt=0, rd=0))
        self.step(special(40, rs=0, rt=0))
        self.assertEqual(self.c.sa, 0xffffffff)
        self.assertEqual(self.r[3], Q)

    def test_copy_state_and_zero(self):
        self.r[0] = Q
        self.f[0] = -1
        self.assertEqual((self.r[0], self.f[0]), (0, 0xffffffff))
        self.step(immediate(9, 5, 0, 0))
        self.assertEqual(self.r[0], 0)
        self.c.hi, self.c.lo, self.c.sa = TAG, 8, 16
        self.c.acc, self.c.fcr31 = 2, 8
        self.step(immediate(4, 6))
        copy = self.c.copy(Memory())
        self.assertEqual(copy, self.c)
        self.assertIs(self.c.copy().memory, self.mem)
        copy.memory.code[8] = immediate(9, 3)
        copy.step()
        self.assertEqual(copy.pc, 32)
        self.assertNotEqual(copy, self.c)
        copy.fpr[0] = 0
        self.assertEqual((self.f[0], self.r[2], self.c.pc), (0xffffffff, 0, 8))


class Scalar(Machine):
    def test_add_sub(self):
        for fn, expected in [(32, -3), (33, -3), (34, -7), (35, -7),
                             (44, -3), (45, -3), (46, -7), (47, -7)]:
            self.result(special(fn), -5, 2, TAG | (expected & D))
        for op in (8, 9, 24, 25):
            self.r[1], self.r[2] = 1 << 32, TAG
            self.step(immediate(op, -1))
            self.assertEqual(self.r[2], TAG | (D if op < 24 else 0xffffffff))
        self.result(special(33), 0x7fffffff, 1, TAG | 0xffffffff80000000)

    def test_overflow_and_resume(self):
        for size, add, sub, addi in [(32, 32, 34, 8), (64, 44, 46, 24)]:
            limit = 1 << (size - 1)
            for word, a in [(special(add), limit - 1), (special(sub), -limit),
                            (immediate(addi, 1), limit - 1)]:
                self.r[1], self.r[2] = a, 1
                before = self.c.copy()
                with self.assertRaises(ee.Trap) as cm:
                    self.step(word)
                self.assertEqual(cm.exception.instruction.word, word)
                self.assertEqual(self.c, before)
                self.c.resume()
                self.assertEqual(self.c.pc, before.pc + 4)

    def test_logic(self):
        for fn, value in [(36, 2), (37, 7), (38, 5), (39, D - 7)]:
            self.result(special(fn), 3, 6, TAG | value)
        for op, value in [(12, 5), (13, 0x1ffff), (14, 0x1fffa)]:
            self.r[1], self.r[2] = 0x10005, TAG
            self.step(immediate(op, -1))
            self.assertEqual(self.r[2], TAG | value)
        self.step(immediate(15, 0x8001, 0))
        self.assertEqual(self.r[2], TAG | 0xffffffff80010000)

    def test_shifts(self):
        for fn, variable, value in [
                (0, 4, D - 3), (2, 6, 0x3fffffff), (3, 7, D),
                (56, 20, D - 3), (58, 22, D >> 2), (59, 23, D)]:
            self.result(special(fn, 0, sa=2), 0, -1, TAG | value)
            self.result(special(variable), 66, -1, TAG | value)
        for fn, expected in [(60, 1 << 35), (62, 1 << 28), (63, D - (1 << 28) + 1)]:
            self.result(special(fn, 0, sa=3), 0, (1 << 63) | 1, TAG | expected)

    def test_set_and_move(self):
        for fn, expected in [(42, 1), (43, 0)]:
            self.result(special(fn), -1, 2, TAG | expected)
            self.assertEqual(self.mem.comparisons[-1], (self.c.pc - 4, D, 2))
        for op, expected in [(10, 0), (11, 1)]:
            self.r[1] = 1
            self.step(immediate(op, -1))
            self.assertEqual(self.r[2] & D, expected)
            self.assertEqual(self.mem.comparisons[-1][1:], (1, D))
        for fn, condition, result in [(10, 0, 7), (11, 0, 0), (10, 1, 0), (11, 1, 7)]:
            self.result(special(fn), 7, TAG | condition, TAG | result)
            self.assertEqual(self.mem.comparisons[-1][1:], (condition, 0))

    def test_traps(self):
        for fn in (12, 13):
            with self.assertRaises(ee.Trap) as cm:
                self.step(special(fn, 0, 0, 0) | (12345 << 6))
            self.assertEqual(cm.exception.code, 12345)
            self.c.resume()
        for fn, test, a, b in [(48, 8, 2, -1), (49, 9, -1, 2),
                               (50, 10, -1, 2), (51, 11, 2, -1),
                               (52, 12, 2, 2), (54, 14, 1, 2)]:
            self.r[1], self.r[2] = a, b
            for word, code in [(special(fn, sa=7), 103), (immediate(1, b, rt=test), None)]:
                with self.assertRaises(ee.Trap) as cm:
                    self.step(word)
                self.assertEqual(cm.exception.code, code)
                self.assertEqual(self.mem.comparisons[-1], (self.c.pc, a & D, b & D))
                self.c.resume()
        self.step(special(52))

    def test_hints(self):
        for word in [special(15, 0, 0, 0, k) for k in range(32)] + [
                immediate(47, 1), immediate(51, 1)]:
            copy = self.c.copy()
            copy.pc += 4
            self.step(word)
            self.assertEqual(copy, self.c)

    def test_pipeline_moves(self):
        self.c.hi = self.c.lo = TAG | 5
        for encode, expected, keep in [(special, 5, TAG | 12), (mmi, 37, (12 << 64) | 5)]:
            for fn, attr in [(16, "hi"), (18, "lo")]:
                self.result(encode(fn, rs=0, rt=0), 0, 0, TAG | expected)
                self.r[1] = 12
                self.step(encode(fn + 1, rt=0, rd=0))
                self.assertEqual(getattr(self.c, attr), keep)
                setattr(self.c, attr, TAG | 5)

    def test_multiply_add(self):
        for encode, offset in [(special, 0), (mmi, 64)]:
            for unsigned in (0, 1):
                self.c.hi = self.c.lo = Q
                self.result(encode(24 + unsigned), -1, 2, TAG | (D - 1))
                self.assertEqual(self.c.hi >> offset & D, 1 if unsigned else D)
                self.assertEqual(self.c.lo >> offset & D, D - 1)
                self.assertEqual(self.c.hi >> (64 - offset) & D, D)
                self.c.hi = self.c.lo = 0
                self.c.lo = 3 << offset
                self.result(mmi((32 if offset else 0) + unsigned), -1, 2, TAG | 1)
                self.assertEqual(self.c.hi, (2 if unsigned else 0) << offset)
                self.assertEqual(self.c.lo, 1 << offset)

    def test_divide(self):
        for encode, offset in [(special, 0), (mmi, 64)]:
            for fn, a, b, q, r in [(26, -7, 3, -2, -1), (26, -7, 0, 1, -7),
                                    (26, 8, 0, -1, 8), (27, -2, 0, -1, -2),
                                    (27, -1, 2, 0x7fffffff, 1),
                                    (26, -2147483648, -1, -2147483648, 0)]:
                self.r[1], self.r[2] = a, b
                self.c.lo = self.c.hi = 0
                self.step(encode(fn, rd=0))
                self.assertEqual(self.c.lo, (q & D) << offset)
                self.assertEqual(self.c.hi, (r & D) << offset)


class Control(Machine):
    def test_branches(self):
        for op, a, b in [(4, 3, 3), (5, 3, 2), (6, 0, None), (7, 1, None)]:
            for likely in (False, True):
                for taken in (False, True):
                    self.r[1] = a if taken else a ^ 1
                    self.r[2] = b or 0
                    self.check_branch(immediate(op + 16 * likely, -3, rt=2 if b else 0),
                                      taken, likely, False, self.r[1], b or 0)

    def check_branch(self, word, taken, likely, link, a, b):
        self.c.pc = 64
        self.r[31] = TAG
        self.step(word)
        self.assertEqual(self.mem.comparisons[-1], (64, a, b))
        self.assertEqual(self.r[31], TAG | (72 if link else 0))
        if likely and not taken:
            self.assertIsNone(self.c.pending)
            self.assertEqual(self.c.pc, 72)
        else:
            self.assertEqual(self.c.pc, 68)
            self.step(immediate(9, 42, 0, 4))
            self.assertEqual(self.r[4], 42)
            self.assertEqual(self.c.pc, 56 if taken else 72)

    def test_regimm(self):
        for link in (False, True):
            for likely in (False, True):
                for ge in (False, True):
                    for taken in (False, True):
                        self.r[1] = 0 if taken == ge else D
                        rt = 16 * link + 2 * likely + ge
                        self.check_branch(immediate(1, -3, rt=rt), taken, likely,
                                          link, self.r[1], 0)

    def test_cop1_branches(self):
        for mode in range(4):
            for flag in (0, 1):
                self.c.fcr31 = flag << 23
                self.check_branch(immediate(17, -3, 8, mode), flag == mode & 1,
                                  mode >= 2, False, flag, 0)

    def test_jumps(self):
        for word, link in [(jump(2, 92), 0), (jump(3, 92), 31),
                           (special(8, rt=0, rd=0), 0), (special(9, rt=0, rd=1), 1)]:
            self.c.pc = 0
            self.r[1] = 92
            self.step(word)
            self.assertEqual((self.c.pc, self.c.pending), (4, 92))
            self.assertEqual(self.r[link], 8 if link else 0)
            self.step(special(0, 0, 0, 0))
            self.assertEqual(self.c.pc, 92)
        self.c.pc = (1 << 28) - 4
        self.step(jump(2, 0))
        self.assertEqual(self.c.pending, 1 << 28)

    def test_delay_slot_exceptions(self):
        self.step(immediate(5, 7))  # untaken still has a slot
        with self.assertRaises(ee.DelaySlotError) as cm:
            self.step(jump(3, 8))
        self.assertEqual((cm.exception.pc, self.r[31]), (4, 0))
        self.step(0)
        self.step(jump(2, 88))
        with self.assertRaises(ee.Trap) as cm:
            self.step(special(13))
        self.assertEqual(cm.exception.pc, 12)
        self.c.resume()
        self.assertEqual(self.c.pc, 88)
        self.assertIsNone(self.c.pending)


class Transfers(Machine):
    def test_alignment(self):
        self.c.pc = 3
        with self.assertRaises(ee.AddressError) as cm:
            self.c.step()
        self.assertIsNone(cm.exception.instruction)
        self.c.pc = 4
        for op in (33, 35, 37, 39, 41, 43, 49, 55, 57, 63):
            with self.assertRaises(ee.AddressError) as cm:
                self.step(immediate(op, -1))
            self.assertEqual(cm.exception.address, 0xffffffff)
            self.assertEqual(cm.exception.instruction.word >> 26, op)
            self.assertEqual(self.c.pc, 4)

    def test_transfers(self):
        self.r[1] = 16
        for size, store, load, unsigned in [(1, 40, 32, 36), (2, 41, 33, 37),
                                            (4, 43, 35, 39), (8, 63, 55, None),
                                            (16, 31, 30, None)]:
            self.mem.data.clear()
            value = (1 << (size * 8)) - 2
            self.r[2] = -2
            self.step(immediate(store, -1 if size == 16 else -16))
            self.assertEqual(self.mem.load(0, size), value)
            self.r[2] = TAG
            self.step(immediate(load, -7 if size == 16 else -16))
            self.assertEqual(self.r[2], TAG | (D - 1) if size < 16 else Q - 1)
            if unsigned:
                self.step(immediate(unsigned, -16))
                self.assertEqual(self.r[2], TAG | value)
        self.f[2] = 1234
        self.step(immediate(57, 0))
        self.assertEqual(self.mem.load(16, 4), 1234)
        self.step(immediate(49, 0, rt=3))
        self.assertEqual(self.f[3], 1234)

    def test_unaligned(self):
        for size, left, right, store_left, store_right in [
                (4, 34, 38, 42, 46), (8, 26, 27, 44, 45)]:
            original = bytes(range(128, 128 + size))
            register = bytes(range(193, 193 + size))
            value = int.from_bytes(register, "little")
            for offset in range(size):
                for op, expected in [(left, register[:size-offset-1] + original[:offset+1]),
                                     (right, original[offset:] + register[size-offset:])]:
                    self.mem.data = dict(enumerate(original))
                    self.r[2] = TAG | value
                    self.step(immediate(op, offset))
                    low = int.from_bytes(expected, "little", signed=True) & D
                    self.assertEqual(self.r[2], TAG | low)
                for op, start, expected in [(store_left, 0, register[size-offset-1:]),
                                            (store_right, offset, register[:size-offset])]:
                    self.mem.data.clear()
                    self.r[2] = TAG | value
                    self.step(immediate(op, offset))
                    self.assertEqual(self.mem.data, dict(enumerate(expected, start)))


class Packed(Machine):
    def test_funnel(self):
        self.r[1] = 5
        self.step(special(41, rt=0, rd=0))
        self.step(special(40, rs=0, rt=0))
        self.assertEqual(self.r[3], 5)
        for regimm, distance in [(24, 3), (25, 6)]:
            self.r[1] = 5
            self.step(immediate(1, 6, rt=regimm))
            self.assertEqual(self.c.sa, 8 * distance)
            self.result(mmi(40, 27), 9, Q, (10 << (128 - 8 * distance)) - 1)
        self.c.sa = 0
        self.result(mmi(40, 27), 1, 2, 2)

    def test_logic_and_copies(self):
        for fn, sub, value in [(9, 18, 2), (9, 19, 5), (41, 18, 7), (41, 19, Q-7)]:
            self.result(mmi(fn, sub), 3, 6, value)
        a, b = words(1, 2, 3, 4), words(5, 6, 7, 8)
        self.result(mmi(9, 14), a, b, words(5, 6, 1, 2))
        self.result(mmi(41, 14), a, b, words(3, 4, 7, 8))
        self.result(mmi(4, rt=0), words(1, -1, 4, 5), 0, TAG | words(30, 31))

    def test_lanes(self):
        for width, base in [(32, 0), (16, 4), (8, 8)]:
            mask = (1 << width) - 1
            high = mask >> 1
            low = high + 1
            # Low lanes include both signed extremes, -1 and zero.
            def vector(*v):
                return sum((x & mask) << (width * j) for j, x in enumerate(v))

            a, b = vector(high, low, -1, 0), vector(1, -1, -1, 1)
            for fn, sub, expected in [
                    (8, 0, vector(low, high, -2, 1)),
                    (8, 1, vector(high-1, low+1, 0, -1)),
                    (8, 2, vector(-1, 0, 0, 0)),
                    (8, 16, vector(high, low, -2, 1)),
                    (8, 17, vector(high-1, low+1, 0, -1)),
                    (40, 16, vector(low, -1, -1, 1)),
                    (40, 17, vector(high-1, 0, 0, 0)),
                    (40, 2, Q ^ vector(-1, -1, 0, -1))]:
                self.result(mmi(fn, base+sub), a, b, expected)
            self.result(mmi(8, base+17), a, vector(-1, 1), a)
            if width != 8:
                self.result(mmi(8, base+3), a, b, vector(high, -1, -1, 1))
                self.result(mmi(40, base+3), a, b, vector(1, low, -1, 0))
                self.result(mmi(40, base+1, rs=0), 0, a, vector(high, high, 1, 0))
        self.result(mmi(40, 4), halves(*([2]*8)), halves(*([3]*8)),
                    halves(-1, -1, -1, -1, 5, 5, 5, 5))

    def test_shifts(self):
        for base, emit in [(52, halves), (60, words)]:
            for fn, expected in [(base, -4), (base+2, (1 << (14 if base == 52 else 30))-1),
                                 (base+3, -1)]:
                self.result(mmi(fn, 2, rs=0), 0, emit(-1), emit(expected))
        # Only the low five bits in each doubleword supply the shift.
        a, b = words(33, 3, 34, 7), words(-2, 4, 8, 9)
        self.result(mmi(9, 2), a, b, words(-4, -1, 32, 0))
        self.result(mmi(9, 3), a, b, words(0x7fffffff, 0, 2, 0))
        self.result(mmi(41, 3), a, b, words(-1, -1, 2, 0))

    def test_packed_comparisons(self):
        self.result(mmi(8, 2), words(-1, 1, 0, 3), words(0, 0, 1, 3), words(0, -1))
        self.assertEqual(self.mem.comparisons, [(0, 0xffffffff, 0), (0, 1, 0),
                                                (0, 0, 1), (0, 3, 3)])

    def test_permutations(self):
        a, b = halves(*range(8)), halves(*range(8, 16))
        for fn, sub, expected in [
                (9, 26, halves(2, 1, 0, 3, 6, 5, 4, 7)),
                (9, 27, halves(3, 2, 1, 0, 7, 6, 5, 4)),
                (41, 26, halves(0, 2, 1, 3, 4, 6, 5, 7)),
                (41, 27, halves(0, 0, 0, 0, 4, 4, 4, 4)),
                (9, 30, halves(4, 5, 2, 3, 0, 1, 6, 7)),
                (41, 30, halves(0, 1, 4, 5, 2, 3, 6, 7)),
                (9, 31, halves(2, 3, 4, 5, 0, 1, 6, 7))]:
            self.result(mmi(fn, sub, rs=0), 0, a, expected)
        self.result(mmi(9, 10), a, b, halves(8, 4, 9, 5, 10, 6, 11, 7))
        self.result(mmi(41, 10), a, b, halves(8, 0, 10, 2, 12, 4, 14, 6))

    def test_extend_and_pack(self):
        for sub, size in [(18, 4), (22, 2), (26, 1)]:
            # Label the lanes with their source byte offsets.
            def vector(indices):
                return int.from_bytes(b"".join(k.to_bytes(size, "little") for k in indices),
                                      "little")

            a, b = vector(range(16, 32, size)), vector(range(0, 16, size))
            for fn, start in [(8, 0), (40, 8)]:
                expected = vector(x for k in range(start, start+8, size) for x in (k, k+16))
                self.result(mmi(fn, sub), a, b, expected)
            self.result(mmi(8, sub+1), a, b, vector(range(0, 32, size*2)))
        self.result(mmi(8, 30, rs=0), 0, 0xffff, 0x80f8f8f8)
        self.result(mmi(8, 31, rs=0), 0, 0xffffffff, 0xffff)

    def test_packed_moves(self):
        lo = words(1, 2, 5, 6)
        hi = words(3, 4, 7, 8)
        for sub, value in [(8, hi), (9, lo)]:
            self.r[1] = value
            self.step(mmi(41, sub, rt=0, rd=0))
            self.result(mmi(9, sub, rs=0, rt=0), 0, 0, value)
        for mode, value in [(0, words(1, 3, 5, 7)), (1, words(2, 4, 6, 8)),
                            (3, halves(*range(1, 9)))]:
            self.result(mmi(48, mode, 0, 0), 0, 0, value)
        self.r[1] = words(0, 1, 0, -1)
        self.step(mmi(49, rt=0, rd=0))
        self.assertEqual(self.c.hi, words(1, 4, -1, 8))
        self.assertEqual(self.c.lo, words(0, 2, 0, 6))
        self.result(mmi(48, 2, 0, 0), 0, 0, words(0x7fffffff, 0, 0x80000000, -1))
        self.c.lo = words(99999, -99999, 0, 0)
        self.result(mmi(48, 4, 0, 0), 0, 0, halves(32767, -32768, 1, 4, 0, 0, -1, 8))

    def test_word_products(self):
        a, b = words(-2, 9, 4, 6), words(3, 5, -1, 7)
        for fn, hi1, hi2 in [(9, -1, -1), (41, 2, 3)]:
            self.result(mmi(fn, 12), a, b, words(-6, hi1, -4, hi2))
            self.assertEqual(self.c.lo, words(-6, -1, -4, -1))
            self.assertEqual(self.c.hi, words(hi1, hi1 >> 31, hi2, hi2 >> 31))
            self.result(mmi(fn, 0), a, b, words(-12, 2*hi1+1, -8, 2*hi2+1))
        self.c.hi = self.c.lo = 0
        self.result(mmi(9, 4), a, b, words(6, 0, 4, 0))

    def test_half_products(self):
        a = halves(-1, 2, 3, 4, 5, 6, 7, 8)
        b = halves(*([2]*8))
        for sub, scale in [(28, 2), (16, 4), (20, 2)]:
            self.result(mmi(9, sub), a, b, words(-scale, 3*scale, 5*scale, 7*scale))
            self.assertEqual(self.c.lo, words(-scale, 2*scale, 5*scale, 6*scale))
            self.assertEqual(self.c.hi, words(3*scale, 4*scale, 7*scale, 8*scale))
        self.result(mmi(9, 17), a, b, words(2, 14, 22, 30))
        self.assertEqual(self.c.hi, words(14, 8, 30, 16))
        self.result(mmi(9, 21), a, b, words(6, 2, 2, 2))
        self.assertEqual(self.c.lo, words(6, 1, 2, -11))

    def test_parallel_division(self):
        self.r[1], self.r[2] = words(-7, 5, 8, -9), words(2, 8, 0, 7)
        for fn, q, r in [(9, -3, -1), (41, 0x7ffffffc, 1)]:
            self.step(mmi(fn, 13, rd=0))
            self.assertEqual(self.c.lo, words(q, q >> 31, -1, -1))
            self.assertEqual(self.c.hi, words(r, r >> 31, 8, 0))
        self.r[2] = -2
        self.step(mmi(9, 29, rd=0))
        self.assertEqual(self.c.lo, words(3, -2, -4, 4))
        self.assertEqual(self.c.hi, words(-1, 1, 0, -1))


ONE = 0x3f800000
TWO = 0x40000000
THREE = 0x40400000
FOUR = 0x40800000
HALF = 0x3f000000
NEG = 1 << 31
MAX = 0x7fffffff
MIN = 1 << 23
U, O, Z, I = 1 << 14, 1 << 15, 1 << 16, 1 << 17
CC = 1 << 23


class Floating(Machine):
    def calc(self, fn, a, b, expected, flags=0):
        self.c.fcr31 = 0
        self.f[1], self.f[2] = a, b
        word = fp(fn, fs=0 if fn == 4 else 1, ft=0 if fn in (5, 6, 7, 36) else 2)
        ins = self.step(word)
        self.assertEqual(self.f[3], expected, ins.mnemonic)
        self.assertEqual(self.c.fcr31, flags | (flags >> 11), ins.mnemonic)

    def test_moves_and_control(self):
        self.r[2] = TAG | NEG
        self.step(fp(0, fd=0, fmt=4))
        self.assertEqual(self.f[1], NEG)
        self.step(fp(0, fd=0, fmt=0))
        self.assertEqual(self.r[2], TAG | 0xffffffff80000000)
        self.r[2] = Q
        self.step(fp(0, fs=31, fd=0, fmt=6))
        self.assertEqual(self.c.fcr31, 0x83c078)
        self.step(fp(0, fs=31, fd=0, fmt=2))
        self.assertEqual(self.r[2], (Q ^ D) | 0x183c079)
        self.step(fp(0, fs=0, fd=0, fmt=2))
        self.assertEqual(self.r[2] & D, 0x2e00)

    def test_range_and_signed_zero(self):
        self.calc(0, NEG | 1, NEG | 55, NEG)
        self.calc(1, ONE, ONE, 0)
        self.calc(2, NEG | 1, TWO, NEG)
        self.calc(2, MIN | NEG, HALF, NEG, U)
        self.calc(2, MAX | NEG, TWO, MAX | NEG, O)
        self.calc(0, MAX, MAX, MAX, O)
        self.calc(2, 255 << 23, HALF, 254 << 23)
        self.calc(1, MIN + 1, MIN, 0, U)
        # (1 + 2^-23)^2 has one discarded bit.
        self.calc(2, ONE+1, ONE+1, ONE+2)

    def test_guard(self):
        # At gap 24, retain only the smaller operand's hidden bit. At
        # gap 25 even a significand just below two contributes nothing.
        self.calc(1, ONE, (104 << 23) - 1, ONE-1)
        self.calc(1, ONE, (103 << 23) - 1, ONE)
        self.calc(0, ONE, 103 << 23, ONE)
        self.calc(1, HALF, ONE, NEG | HALF)
        self.calc(0, ONE, 1, ONE)

    def test_division(self):
        # 1/3 has repeating binary expansion 0.010101..., truncated.
        self.calc(3, ONE, THREE, 0x3eaaaaaa)
        self.calc(3, NEG | ONE, 1, NEG | MAX, Z)
        self.calc(3, 0, NEG, NEG | MAX, I)
        self.calc(3, MAX, HALF, MAX, O)
        self.calc(3, MIN, TWO, 0, U)
        self.calc(4, 0, TWO, 0x3fb504f3)  # floor(sqrt(2) * 2^23)
        self.calc(4, 0, NEG | FOUR, TWO, I)
        self.calc(4, 0, NEG | 3, NEG)
        self.calc(22, ONE, NEG | FOUR, HALF, I)
        self.calc(22, ONE, NEG, NEG | MAX, Z)
        self.calc(22, 0, 0, MAX, I)
        self.calc(22, NEG | ONE, TWO, NEG | 0x3f3504f3)

    def test_accumulator(self):
        self.f[1], self.f[2], self.f[0] = TWO, ONE, 123
        for fn, expected in [(24, THREE), (25, ONE), (26, TWO), (30, FOUR), (31, TWO)]:
            self.step(fp(fn, fd=0))
            self.assertEqual((self.c.acc, self.f[0]), (expected, 123))
        self.calc(28, ONE, TWO, FOUR)
        self.calc(29, ONE, TWO, 0)
        self.assertEqual(self.c.acc, TWO)
        # Cancellation after a rounded product. A fused operation would
        # leave 2^-46 instead of zero.
        self.c.acc = NEG | (ONE+2)
        self.calc(28, ONE+1, ONE+1, 0)

    def test_conversion(self):
        self.calc(36, 0x3fffffff, 0, 1)
        self.calc(36, 0xbfffffff, 0, 0xffffffff)
        self.calc(36, MAX, 0, MAX)
        self.calc(36, MAX | NEG, 0, NEG)
        for value, expected in [(NEG, 0xcf000000), (MAX, 0x4effffff), (0, 0),
                                (0xffffffff, ONE | NEG)]:
            self.f[1] = value
            self.step(fp(32, ft=0, fmt=20))
            self.assertEqual(self.f[3], expected)

    def test_simple_and_flags(self):
        self.calc(5, NEG | ONE, 0, ONE)
        self.calc(6, NEG | 5, 0, NEG | 5)
        self.calc(7, 0, 0, NEG)
        self.calc(40, NEG, 0, 0)
        self.calc(41, 3, NEG | 5, NEG)
        self.assertEqual(self.mem.comparisons[-1][1:], (3, NEG | 5))
        self.calc(41, 0, NEG, NEG)
        self.calc(40, NEG | TWO, NEG | ONE, NEG | ONE)
        self.calc(41, NEG | ONE, NEG | TWO, NEG | TWO)
        for fn in [5, 6, 7, 36, 40, 41]:
            old = CC | I | O | U | 0x78
            self.c.fcr31 = old
            self.step(fp(fn, ft=2 if fn >= 40 else 0))
            self.assertEqual(self.c.fcr31, old if fn in (6, 36) else old & ~(O | U))
        self.calc(2, MAX, TWO, MAX, O)
        self.f[1] = ONE
        self.step(fp(0))
        self.assertEqual(self.c.fcr31, 16)  # sticky overflow survives
        self.calc(3, ONE, 0, MAX, Z)
        self.f[2] = ONE
        self.step(fp(3))
        self.assertEqual(self.c.fcr31, 32)

    def test_exception_groups(self):
        self.calc(3, 0, 0, MAX, I)
        self.f[1] = self.f[2] = ONE
        self.step(fp(0))
        self.assertEqual(self.c.fcr31, I | 64)
        self.step(fp(4, fs=0))
        self.assertEqual(self.c.fcr31, 64)
        # The product overflows and saturates before cancellation.
        self.c.acc = NEG | MAX
        self.calc(28, MAX, TWO, 0, O)

    def test_compare(self):
        for fn, a, b, condition in [(48, ONE, ONE, 0), (50, 0, NEG, CC),
                                     (50, ONE, TWO, 0), (50, 1, 0, CC),
                                     (52, NEG | TWO, NEG | ONE, CC),
                                     (52, 0, NEG, 0), (54, MAX, MAX, CC)]:
            self.f[1], self.f[2] = a, b
            self.c.fcr31 = (CC ^ condition) | I | U
            self.step(fp(fn, fd=0))
            self.assertEqual(self.c.fcr31, condition | I | U)
            self.assertEqual(self.mem.comparisons[-1], (self.c.pc-4, a, b))


class Survey(unittest.TestCase):
    def test_aliases(self):
        for name, word, expected in [
                ("nop", 0, "sll"), ("ssnop", special(0, 0, 0, 0, 1), "sll"),
                ("move", special(33, rt=0), "addu"), ("move", special(37, rt=0), "or"),
                ("move", special(45, rt=0), "daddu"), ("dmove", special(45, rt=0), "daddu"),
                ("b", immediate(4, 3, 0, 0), "beq"), ("bal", immediate(1, 1, 0, 17), "bgezal"),
                ("beqz", immediate(4, 1, rt=0), "beq"), ("bnez", immediate(5, 1, rt=0), "bne"),
                ("beqzl", immediate(20, 1, rt=0), "beql"),
                ("bnezl", immediate(21, 1, rt=0), "bnel"),
                ("neg", special(34, 0), "sub"), ("negu", special(35, 0), "subu"),
                ("dneg", special(46, 0), "dsub"), ("dnegu", special(47, 0), "dsubu"),
                ("not", special(39, rt=0), "nor"), ("li", immediate(9, 1, 0), "addiu"),
                ("li", immediate(13, 1, 0), "ori"), ("li", immediate(25, 1, 0), "daddiu"),
                ("sync.p", special(15, 0, 0, 0, 16), "sync"),
                ("sync.l", special(15, 0, 0, 0), "sync"),
                ("c1", fp(4, fs=0), "sqrt.s"), ("c1", fp(1), "c1")]:
            self.assertEqual(ee.normalise(name, word), expected)

    def test_totals(self):
        pairs = [(0, "nop"), (16 << 26, "mfc0"), (CALL_MICROPROGRAM, "vcallms"),
                 (CALL_MICROPROGRAM, "vcallms"), (special(28), ".word"), (0, "nop"),
                 (CALL_MICROPROGRAM, "vcallms"), (54 << 26, "lqc2")]
        data = b"".join(w.to_bytes(4, "little") for w, _ in pairs)
        asm = dict(zip(range(0, 32, 4), pairs))
        records = [hf.Record(0, 16, ""), hf.Record(16, 8, ""), hf.Record(24, 8, "")]
        result = ee.survey(data, 0, records, range(16), asm)
        self.assertEqual(result.totals(),
                         "3 decoded | 0 disagreements | game_code (words/functions) "
                         "COP0 1/1, COP2 2/1, reserved 0/0 | other (words/functions) "
                         "COP0 0/0, COP2 1/1, reserved 1/1")
        self.assertEqual(len(result.details), 3)
        del asm[0]
        asm[4] = 16 << 26, "nop"
        asm[20] = 1, "nop"
        asm[28] = 0, "or"
        result = ee.survey(data, 0, records, range(16), asm)
        self.assertEqual(len(result.problems), 4)

    def test_command(self):
        word = CALL_MICROPROGRAM
        data = word.to_bytes(4, "little")
        section = SimpleNamespace(address=16, size=4, data=data)
        elf = SimpleNamespace(section=lambda name: section)
        records = {16: hf.Record(16, 4, "0" * 64)}
        with TemporaryDirectory() as tmp, patch.dict("sys.modules", {"hash_functions": hf}):
            root = Path(tmp)
            (root / "asm").mkdir()
            (root / "regions.toml").write_text("[game_code]\nstart=16\nend=20\n")
            source = root / "asm/test.s"
            source.write_text(f"/* 0 {16:08x} {data.hex()} */ vcallms\n")
            out = StringIO()
            with (patch.multiple(hf, ROOT=root, CONFIG=root, original_elf=lambda: (elf, ""),
                                 load_manifest=lambda: records), redirect_stdout(out)):
                self.assertEqual(ee.main(["--survey", "--verbose"]), 0)
                self.assertEqual(len(out.getvalue().splitlines()), 1)
                self.assertIn("COP2 1/1", out.getvalue())
                detail = (root / "build/r5900/survey.txt").read_text()
                self.assertIn("game_code 1 words COP0=0 COP2=1", detail)
                source.unlink()
                self.assertEqual(ee.main(["--survey"]), 1)
                self.assertIn("missing assembly", out.getvalue())

    def test_split_lines(self):
        # Generate synthetic comments from encoded words in file byte order.
        def line(pc, word, name):
            raw = word.to_bytes(4, "little").hex()
            return f"/* {pc:x} {pc:08x} {raw} */ {name}\n"

        cvt = fp(36, ft=0)
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            path = folder / "matchings"
            path.mkdir()
            source = (line(0, cvt, ".word # cvt.w.s # 00000000")
                      + line(4, special(0), ".word # sll # 00200000")
                      + line(8, 0, "nop"))
            (path / "unit.s").write_text(source)
            self.assertEqual(ee.split_words(folder, range(8), hf.INSTRUCTION),
                             {0: (cvt, "cvt.w.s"), 4: (special(0), ".word")})
            (folder / "duplicate.s").write_text(source)
            with self.assertRaises(ValueError):
                ee.split_words(folder, range(8), hf.INSTRUCTION)


if __name__ == "__main__":
    unittest.main()
