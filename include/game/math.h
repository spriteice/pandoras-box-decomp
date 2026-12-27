#ifndef GAME_MATH_H
#define GAME_MATH_H

static inline float AtLeast(float value, float low) {
    return low >? value;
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
