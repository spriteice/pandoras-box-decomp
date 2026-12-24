// differs: return
struct Vector {
    float x, y, z, w;
} __attribute__((aligned(16)));

void cross(Vector *out, const Vector *a, const Vector *b) {
    asm volatile("lqc2 $vf1, 0(%0)" : : "r" (a));
    asm volatile("lqc2 $vf2, 0(%0)" : : "r" (b));
#ifdef NONMATCHING
    asm volatile("vopmula.xyz ACC, $vf2, $vf1");
    asm volatile("vopmsub.xyz $vf3, $vf1, $vf2");
#else
    asm volatile("vopmula.xyz ACC, $vf1, $vf2");
    asm volatile("vopmsub.xyz $vf3, $vf2, $vf1");
#endif
    asm volatile("sqc2 $vf3, 0(%0)" : : "r" (out) : "memory");
}
