#ifndef GAME_MATH_H
#define GAME_MATH_H

#include "game/assert.h"

const float PI = 3.14159265f;
const float HALF_PI = PI * 0.5f;
const float TWO_PI = PI * 2.0f;

extern "C" {
// Cosine of an angle in radians.
float func_00183948(float angle);
// Sine of an angle in radians.
float func_00183A00(float angle);
// Return the sine and write the cosine.
float func_00183B88(float angle, float *cosine);
// Return -1, 0 or 1 according to the sign.
float func_00183BC0(float x);
// Angle from positive z toward x in radians.
float func_00183BF0(float x, float z);
// Arc tangent in radians.
float func_00183CA8(float x);
// Arc sine in radians, zero outside [-1, 1].
float func_00183D78(float x);
// Arc cosine in radians, zero outside [-1, 1].
float func_00183E20(float x);
// Cube root by Newton iteration.
float func_00183EC8(float x);
// Random float in (0, 1].
float func_00184348();
}

// spriteice approved this exception for func_00183CA8, func_00183D78 and
// func_00183E20 only. Use __builtin_fabsf everywhere else.
static inline float AbsoluteValue(float value) {
    float result;
    asm("abs.s %0, %1" : "=f"(result) : "f"(value));
    return result;
}

static inline float AtLeast(float value, float low) {
    return low >? value;
}

// The padded fallback in func_0017D778 shows the assert. As in the integer
// clamp, the compiler loads the upper limit first.
static inline float Clamp(float value, float low, float high) {
    GAME_ASSERT();
    return (value >? low) <? high;
}

// Truncate within one FPU register, then move the result to a general register.
// spriteice allowed this exception for func_00170EA8 and func_00142E00 only. Use a cast
// elsewhere.
static inline int ToInt(float value) {
    float word;
    int result;
    asm("cvt.w.s %0, %1" : "=f"(word) : "f"(value));
    asm("mfc1 %0, %1" : "=r"(result) : "f"(word));
    return result;
}

#endif
