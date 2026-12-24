// same
struct Vector {
    float x, y, z, w;
} __attribute__((aligned(16)));

extern int outside[2];

int classify(const Vector *point) {
    int flags;
    asm volatile("
        lqc2       $vf1, 0(%1)
        vclipw.xyz $vf1, $vf1w
        vnop
        vnop
        vnop
        vnop
        vnop
        cfc2       %0, $vi18
    " : "=r" (flags) : "r" (point));
    if ((flags & 0x3f) == 0)
        return 1;
#ifdef NONMATCHING
    outside[1] = flags & 0x30;
    outside[0] = flags & 0xf;
#else
    outside[0] = flags & 0xf;
    outside[1] = flags & 0x30;
#endif
    return 0;
}
