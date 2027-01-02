#include "game/libc.h"
#include "game/math.h"
#include "game/vector.h"

// Coefficients for the ninth, seventh, fifth and third powers in lane order.
typedef float SineCoefficients[4] __attribute__((aligned(16)));
SineCoefficients D_0029C7F0 = {
    2.60188699e-06f, -0.000198074136f, 0.0083330255f, -0.166666567f
};

// All three routines load the same constants and truncate the number of
// turns toward zero. Subtract those turns to get a signed remainder.
// The callers name their operands, because the paired routine has no output.
#define REDUCE_ANGLE(coefficients, table, angle, pi, twoPi, halfPi) \
    "lqc2 " coefficients ", 0(" table ")\n\t" \
    "li.s $f1, " pi "\n\t" \
    "li.s $f2, " twoPi "\n\t" \
    "li.s $f3, " halfPi "\n\t" \
    "mtc1 $0, $f4\n\t" \
    "mtc1 " angle ", $f5\n\t" \
    "div.s $f6, $f5, $f2\n\t" \
    "cvt.w.s $f6, $f6\n\t" \
    "cvt.s.w $f6, $f6\n\t" \
    "adda.s $f5, $f4\n\t" \
    "msub.s $f5, $f6, $f2\n\t"

// Fold to [-pi, 0] and shift by half pi for the sine polynomial.
#define COSINE_ARGUMENT(dest) \
    "sub.s $f6, $f4, $f5\n\t" \
    "min.s $f6, $f5, $f6\n\t" \
    "sub.s $f7, $f4, $f6\n\t" \
    "sub.s $f7, $f7, $f2\n\t" \
    "max.s $f6, $f6, $f7\n\t" \
    "add.s $f6, $f6, $f3\n\t" \
    "mfc1 " dest ", $f6\n\t"

// Reflect about half pi, minus half pi and half pi again.
#define SINE_ARGUMENT(value, dest) \
    "sub.s $f7, $f1, $f5\n\t" \
    "min.s " value ", $f5, $f7\n\t" \
    "sub.s $f7, $f4, $f1\n\t" \
    "sub.s $f7, $f7, " value "\n\t" \
    "max.s " value ", " value ", $f7\n\t" \
    "sub.s $f7, $f1, " value "\n\t" \
    "min.s " value ", " value ", $f7\n\t" \
    "mfc1 " dest ", " value "\n\t"

// Multiply each coefficient by the argument and build the even powers.
// Accumulate the linear term and the four products in ascending order.
#define SINGLE_ANGLE_POLYNOMIAL \
    "qmtc2 %0, $vf1\n\t" \
    "vmul.xy $vf2, $vf1, $vf1\n\t" \
    "vmulw.xy $vf12, $vf1, $vf10w\n\t" \
    "vmulz.xy $vf13, $vf1, $vf10z\n\t" \
    "vmuly.xy $vf14, $vf1, $vf10y\n\t" \
    "vmul.xy $vf4, $vf2, $vf2\n\t" \
    "vmulx.xy $vf15, $vf1, $vf10x\n\t" \
    "vaddax.xy ACC, $vf1, $vf0x\n\t" \
    "vmadda.xy ACC, $vf2, $vf12\n\t" \
    "vmul.xy $vf6, $vf4, $vf2\n\t" \
    "vmul.xy $vf8, $vf4, $vf4\n\t" \
    "vmadda.xy ACC, $vf4, $vf13\n\t" \
    "vmadda.xy ACC, $vf6, $vf14\n\t" \
    "vmadd.xy $vf31, $vf8, $vf15\n\t" \
    "qmfc2 %0, $vf31"

// Approximate the cosine of an angle in radians.
float func_00183948(float angle) {
    float result;
    asm(REDUCE_ANGLE("$vf10", "%1", "%2", "%3", "%4", "%5")
        COSINE_ARGUMENT("%0") SINGLE_ANGLE_POLYNOMIAL
        : "=&r"(result)
        : "r"(D_0029C7F0), "r"(angle), "F"(PI), "F"(TWO_PI), "F"(HALF_PI)
        : "$f1", "$f2", "$f3", "$f4", "$f5", "$f6", "$f7",
          "vf1", "vf2", "vf4", "vf6", "vf8", "vf10", "vf12",
          "vf13", "vf14", "vf15", "vf31", "accum", "memory");
    return result;
}

// Approximate the sine of an angle in radians.
float func_00183A00(float angle) {
    float result;
    asm(REDUCE_ANGLE("$vf10", "%1", "%2", "%3", "%4", "%5")
        SINE_ARGUMENT("$f5", "%0") SINGLE_ANGLE_POLYNOMIAL
        : "=&r"(result)
        : "r"(D_0029C7F0), "r"(angle), "F"(PI), "F"(TWO_PI), "F"(HALF_PI)
        : "$f1", "$f2", "$f3", "$f4", "$f5", "$f6", "$f7",
          "vf1", "vf2", "vf4", "vf6", "vf8", "vf10", "vf12",
          "vf13", "vf14", "vf15", "vf31", "accum", "memory");
    return result;
}

// Leave sine in x and cosine in y of the last VU0 vector register.
// Only the wrapper below reads this private result.
static void func_00183AB8(float angle) {
    asm volatile(REDUCE_ANGLE("$vf17", "%0", "%1", "%2", "%3", "%4")
        COSINE_ARGUMENT("$3") SINE_ARGUMENT("$f8", "$2")
        // Pack the folded arguments for parallel evaluation.
        "pextlw $2, $3, $2\n\t"
        "qmtc2 $2, $vf16\n\t"
        // Form the same powers and coefficient products in both lanes.
        "vmul.xy $vf18, $vf16, $vf16\n\t"
        "vmulw.xy $vf19, $vf16, $vf17w\n\t"
        "vmulz.xy $vf20, $vf16, $vf17z\n\t"
        "vmuly.xy $vf25, $vf16, $vf17y\n\t"
        "vmul.xy $vf26, $vf18, $vf18\n\t"
        "vmulx.xy $vf27, $vf16, $vf17x\n\t"
        // Accumulate through the ninth power.
        "vaddax.xy ACC, $vf16, $vf0x\n\t"
        "vmadda.xy ACC, $vf18, $vf19\n\t"
        "vmul.xy $vf28, $vf26, $vf18\n\t"
        "vmul.xy $vf29, $vf26, $vf26\n\t"
        "vmadda.xy ACC, $vf26, $vf20\n\t"
        "vmadda.xy ACC, $vf28, $vf25\n\t"
        "vmadd.xy $vf31, $vf29, $vf27"
        :
        : "r"(D_0029C7F0), "r"(angle), "F"(PI), "F"(TWO_PI), "F"(HALF_PI)
        : "$2", "$3", "$f1", "$f2", "$f3", "$f4", "$f5", "$f6", "$f7", "$f8",
          "vf16", "vf17", "vf18", "vf19", "vf20", "vf25", "vf26",
          "vf27", "vf28", "vf29", "vf31", "accum", "memory");
}

#undef REDUCE_ANGLE
#undef COSINE_ARGUMENT
#undef SINE_ARGUMENT
#undef SINGLE_ANGLE_POLYNOMIAL

// Extract both lanes of the private result before returning to C++.
static inline float ReadSineCosine(float *cosine) {
    Quadword pair, high;
    float sine, cosineValue;
    asm volatile("qmfc2 %1, $vf31\n\t"
                 "mtc1 %1, %2\n\t"
                 "prot3w %0, %1\n\t"
                 "mtc1 %0, %3"
                 : "=r"(high), "=r"(pair), "=f"(sine), "=f"(cosineValue));
    *cosine = cosineValue;
    // Only the instruction order shows the assert. Both restores follow the store.
    GAME_ASSERT();
    return sine;
}

// Return the sine and store the cosine of the same angle.
float func_00183B88(float angle, float *cosine) {
    func_00183AB8(angle);
    return ReadSineCosine(cosine);
}

union FloatWord {
    float value;
    unsigned int bits;
};

// Both zeros give zero. Otherwise copy the sign bit onto 1.0.
float func_00183BC0(float x) {
    const unsigned int sign = 0x80000000;
    const unsigned int one = 0x3F800000;
    FloatWord input, result;
    input.value = x;
    result.bits = (input.bits & sign) | one;
    if ((input.bits << 1) == 0) {
        result.bits = 0;
    }
    return result.value;
}

// Angle in radians from the positive z axis toward x.
float func_00183BF0(float x, float z) {
    if (z == 0.0f) {
        return func_00183BC0(x) * HALF_PI;
    }

    float offset = 0.0f;
    if (!(z > 0.0f)) {
        if (x == 0.0f) {
            return PI;
        }
        offset = func_00183BC0(x) * PI;
    }
    return offset + func_00183CA8(x / z);
}

// Approximate the arc tangent in radians using a polynomial on [0, 1].
float func_00183CA8(float x) {
    bool negative = x < 0.0f;
    x = AbsoluteValue(x);
    bool inverted = x > 1.0f;
    if (inverted) {
        x = 1.0f / x;
    }

    float s = x * x;
    float p = 0.0208350997f;
    p = p * s - 0.0851330012f;
    p = p * s + 0.180141002f;
    p = p * s - 0.330299497f;
    p = p * s + 0.999866009f;
    p *= x;

    if (inverted) {
        p = HALF_PI - p;
    }
    if (negative) {
        p = -p;
    }
    return p;
}

// Coefficients of the cubic shared by arc sine and arc cosine.
const float ARC_C3 = -0.0187292993f;
const float ARC_C2 = 0.0742610022f;
const float ARC_C1 = 0.212114394f;  // subtracted
const float ARC_C0 = 1.57072878f;

// Approximate the arc sine in radians. Return zero outside [-1, 1].
float func_00183D78(float x) {
    bool negative = x < 0.0f;
    x = AbsoluteValue(x);
    if (x > 1.0f) {
        return 0.0f;
    }

    float angle = ((x * ARC_C3 + ARC_C2) * x - ARC_C1) * x + ARC_C0;
    float root = SquareRoot(1.0f - x);
    angle = HALF_PI - angle * root;
    if (negative) {
        angle = -angle;
    }
    return angle;
}

// Approximate the arc cosine in radians. Return zero outside [-1, 1].
float func_00183E20(float x) {
    bool negative = x < 0.0f;
    float a = AbsoluteValue(x);
    if (a > 1.0f) {
        return 0.0f;
    }

    float angle = ARC_C3;
    angle = angle * a + ARC_C2;
    angle = angle * a - ARC_C1;
    angle = angle * a + ARC_C0;
    angle *= SquareRoot(1.0f - a);
    if (negative) {
        angle = PI - angle;
    }
    return angle;
}

// Cube root by Newton's method, with no check for zero.
float func_00183EC8(float x) {
    float r = SquareRoot(x);
    float y = SquareRoot(r) + r * (1.0f / 16.0f);
    float nineX = x * 9.0f;
    // Keep three times the estimate between steps.
    y = x / (y * y) + (y + y);
    y = nineX / (y * y) + y * (2.0f / 3.0f);
    y = nineX / (y * y) + y * (2.0f / 3.0f);
    y = nineX / (y * y) + y * (2.0f / 3.0f);
    return (nineX / (y * y) + y * (2.0f / 3.0f)) * (1.0f / 3.0f);
}

static inline void ScaleQuaternion(Quaternion &rotation, float root) {
    rotation.q = MultiplyRowX(rotation, PackX(0.5f / root));
}

// Convert three rotation rows to a quaternion. Solve for w with a
// nonnegative trace. Otherwise solve for the axis with the largest diagonal.
Quaternion::Quaternion(Vector r0, Vector r1, Vector r2) {
    Quadword a = r0.q, b = r1.q, c = r2.q;
    // Only the instruction order shows the assert. The third row reaches
    // VU0 first and the comparison loads zero after the trace is formed.
    GAME_ASSERT();
    Quadword trace = AddZToX(AddYToX(a, b), c);
    if (GetX(trace) >= 0.0f) {
        float s = SquareRoot(GetX(AddScalarToX(trace, 1.0f)));
        SetXFromZ(*this, SubtractYFromZ(b, c));
        SetYFromX(*this, SubtractZFromX(c, a));
        SetZFromY(*this, SubtractXFromY(a, b));
        SetW(*this, s * s);
        ScaleQuaternion(*this, s);
        return;
    }

    float yy = GetY(b);
    float xx = GetX(a);
    bool yLarger = yy > xx;
    if (yLarger) {
        bool yLargest = GetZ(c) < yy;
        if (yLargest) {
            Quadword difference = SubtractZFromY(b, AddXToZ(c, a));
            float s = SquareRootY(AddToY(difference, PackX(1.0f)));
            SetZFromY(*this, AddZToY(c, b));
            SetXFromX(*this, AddYToX(b, a));
            SetWFromX(*this, SubtractZFromX(c, a));
            SetY(*this, s * s);
            ScaleQuaternion(*this, s);
            return;
        }
    } else {
        bool xLargest = GetZ(c) < xx;
        if (xLargest) {
            Quadword difference = SubtractYFromX(a, AddZToY(b, c));
            float s = SquareRoot(GetX(AddScalarToX(difference, 1.0f)));
            SetYFromX(*this, AddYToX(b, a));
            SetZFromZ(*this, AddXToZ(a, c));
            SetWFromZ(*this, SubtractYFromZ(b, c));
            SetX(*this, s * s);
            ScaleQuaternion(*this, s);
            return;
        }
    }

    Quadword difference = SubtractXFromZ(c, AddYToX(a, b));
    float s = SquareRootZ(AddToZ(difference, PackX(1.0f)));
    SetZ(*this, s * s);
    SetXFromZ(*this, AddXToZ(a, c));
    SetYFromY(*this, AddZToY(c, b));
    SetWFromY(*this, SubtractXFromY(a, b));
    ScaleQuaternion(*this, s);
}

// The blend uses a half turn slightly smaller than PI.
const float BLEND_HALF_TURN = 3.14159203f;

// Blend from a to b on the sphere as t goes from 0 to 1. Of b and -b, take the
// one nearer to a. Each unit of turns adds about half a turn to the way, so an
// even number still ends there. Nearly equal inputs blend linearly and ignore
// turns.
Quaternion func_00184210(Quaternion a, Quaternion b, float t, float turns) {
    float dot = Dot4(a.q, b.q);
    if (dot < 0.0f) {
        Negate(b);
        dot = -dot;
    }

    float first, second;
    if (1.0f - dot > 1e-07f) {
        float angle = func_00183E20(dot);
        float total = angle + turns * BLEND_HALF_TURN;
        float scale = 1.0f / func_00183A00(angle);
        float share = t * total;
        first = func_00183A00(angle - share) * scale;
        second = func_00183A00(share) * scale;
    } else {
        first = 1.0f - t;
        second = t;
    }

    Quaternion result;
    result.q = Add(MultiplyRowX(a, PackX(first)), MultiplyRowX(b, PackX(second)));
    return result;
}

const int RANDOM_MODULUS = 65537;

// Map the random integer to (0, 1].
float func_00184348() {
    return (rand() % RANDOM_MODULUS + 1) / float(RANDOM_MODULUS);
}

// Adding 128 truncates the product to steps of 1/65536. Remove the bias and
// subtract the full product to leave minus the part that was cut off.
static inline Vector NegativeRemainder(Quadword seed, Quadword bias, Quadword constants) {
    register int acc asm("accum");
    Vector result;
    asm("vaddax.xyzw ACC, %1, $vf0x" : "=a"(acc) : "j"(bias));
    asm("vmadday.xyzw ACC, %1, %2y" : "=a"(acc) : "j"(seed), "j"(constants), "0"(acc));
    asm("vmsubaw.xyzw ACC, %1, $vf0w" : "=a"(acc) : "j"(bias), "0"(acc));
    asm("vmsuby.xyzw %0, %1, %2y" : "=j"(result.q) : "j"(seed), "j"(constants), "a"(acc));
    return result;
}

// Multiply the negative remainder by -65537 and truncate again.
static inline Vector ScaleRemainder(Quadword remainder, Quadword bias, Quadword constants) {
    register int acc asm("accum");
    Vector result;
    asm("vaddax.xyzw ACC, %1, $vf0x" : "=a"(acc) : "j"(bias));
    asm("vmsubaz.xyzw ACC, %1, %2z" : "=a"(acc) : "j"(remainder), "j"(constants), "0"(acc));
    asm("vmsubw.xyzw %0, %1, $vf0w" : "=j"(result.q) : "j"(bias), "a"(acc));
    return result;
}

// Advance four random floats by one step of a second generator, which multiplies
// by 75 modulo 65537. In floats that is about the fractional part of 75 times the
// seed. The 1/65536 steps move a few of the points where it wraps.
RandomVector::RandomVector() {
    // Only the order shows the assert. The compiler copies the object
    // pointer before saving the floats.
    GAME_ASSERT();
    float x = func_00184348();
    float y = func_00184348();
    float z = func_00184348();
    float w = func_00184348();
    FloatVector seed(x, y, z, w);

    const float roundingBias = 128.0f;
    const float multiplierOverModulus = 0.001144392f;  // About 75 / 65537.
    FloatVector constants(roundingBias, multiplierOverModulus, RANDOM_MODULUS);
    Vector bias = BroadcastX(constants.q);
    seed.q = NegativeRemainder(seed.q, bias.q, constants.q).q;
    seed.q = ScaleRemainder(seed.q, bias.q, constants.q).q;
    q = seed.q;
}

static inline void RotateRowX(Vector &v, float cosine, float sine) {
    Vector row = v;
    float y = GetY(SubtractZFromY(MultiplyYByX(row.q, PackXInPlace(cosine)),
                                  MultiplyZByX(row.q, PackXInPlace(sine))));
    SetZFromZ(v, AddYToZ(MultiplyZByX(row.q, PackXInPlace(cosine)),
                         MultiplyYByX(row.q, PackXInPlace(sine))));
    SetY(v, y);
}

// Rotate the first three rows about X in place.
void func_00184488(Matrix *m, float angle) {
    float cosine;
    float sine = func_00183B88(angle, &cosine);
    RotateRowX(m->x, cosine, sine);
    RotateRowX(m->y, cosine, sine);
    RotateRowX(m->z, cosine, sine);
}

static inline void RotateRowY(Vector &v, float cosine, float sine) {
    Vector row = v;
    float x = GetZ(AddXToZ(MultiplyZByX(row.q, PackXInPlace(sine)),
                           MultiplyXByX(row.q, PackXInPlace(cosine))));
    SetZFromZ(v, SubtractXFromZ(MultiplyZByX(row.q, PackXInPlace(cosine)),
                                MultiplyXByX(row.q, PackXInPlace(sine))));
    SetX(v, x);
}

// Rotate the first three rows about Y in place.
void func_00184578(Matrix *m, float angle) {
    float cosine;
    float sine = func_00183B88(angle, &cosine);
    RotateRowY(m->x, cosine, sine);
    RotateRowY(m->y, cosine, sine);
    RotateRowY(m->z, cosine, sine);
}

static inline void RotateRowZ(Vector &v, float cosine, float sine) {
    Vector row = v;
    float x = GetX(SubtractYFromX(MultiplyXByX(row.q, PackXInPlace(cosine)),
                                  MultiplyYByX(row.q, PackXInPlace(sine))));
    SetYFromY(v, AddXToY(MultiplyYByX(row.q, PackXInPlace(cosine)),
                         MultiplyXByX(row.q, PackXInPlace(sine))));
    SetX(v, x);
}

// Rotate the first three rows about Z in place.
void func_00184668(Matrix *m, float angle) {
    float cosine;
    float sine = func_00183B88(angle, &cosine);
    RotateRowZ(m->x, cosine, sine);
    RotateRowZ(m->y, cosine, sine);
    RotateRowZ(m->z, cosine, sine);
}

// Set the rotation about a unit axis. The caller supplies the w components
// and the entire fourth row, which stay unchanged.
void func_00184748(Matrix *m, Vector axis, float angle) {
    float cosine;
    float sine = func_00183B88(angle, &cosine);
    float t = 1.0f - cosine;
    SetXFromX(m->x, AddScalarToX(MultiplyXByX(SquareX(axis.q), PackX(t)), cosine));
    SetYFromY(m->y, AddToY(MultiplyYByX(SquareY(axis.q), PackX(t)), PackX(cosine)));
    SetZFromZ(m->z, AddToZ(MultiplyZByX(SquareZ(axis.q), PackX(t)), PackX(cosine)));

    float product = GetX(MultiplyXByX(MultiplyXByY(axis.q, axis.q), PackX(t)));
    float turn = GetZ(MultiplyZByX(axis.q, PackX(sine)));
    SetX(m->y, product + turn);
    SetY(m->x, product - turn);

    product = GetX(MultiplyXByX(MultiplyXByZ(axis.q, axis.q), PackX(t)));
    turn = GetY(MultiplyYByX(axis.q, PackX(sine)));
    SetX(m->z, product - turn);
    SetZ(m->x, product + turn);

    product = GetY(MultiplyYByX(MultiplyYByZ(axis.q, axis.q), PackX(t)));
    turn = GetX(MultiplyXByX(axis.q, PackX(sine)));
    SetY(m->z, product + turn);
    SetZ(m->y, product - turn);
}

// Rotate in place about X, then Y, then Z.
void func_001848C8(Matrix *m, float x, float y, float z) {
    func_00184488(m, x);
    func_00184578(m, y);
    func_00184668(m, z);
}

// Build the same rotation from the identity matrix.
void func_00184920(Matrix *m, float x, float y, float z) {
    SetIdentity(*m);
    func_00184488(m, x);
    func_00184578(m, y);
    func_00184668(m, z);
}
