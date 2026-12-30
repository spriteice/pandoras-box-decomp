#ifndef GAME_MATH_H
#define GAME_MATH_H

#include "game/assert.h"

extern "C" {
// Sine and cosine approximations in radians.
float func_00183A00(float x);
float func_00183948(float x);
// The angle of a direction, in radians.
float func_00183BF0(float x, float z);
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
