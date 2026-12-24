// same
struct Vector {
    float x, y, z, w;
} __attribute__((aligned(16)));

extern void use(Vector *);

void transform(Vector *out, const Vector *rows, const Vector *in, int count) {
    count &= 3;
    do {
        asm volatile("
            lqc2    $vf1, 0x0(%0)
            lqc2    $vf2, 0x10(%0)
            lqc2    $vf3, 0x20(%0)
            lqc2    $vf4, 0x30(%0)
            lqc2    $vf5, 0x0(%1)
            vmulax  ACC, $vf1, $vf5x
            vmadday ACC, $vf2, $vf5y
            vmaddaz ACC, $vf3, $vf5z
            vmaddw  $vf6, $vf4, $vf5w
            sqc2    $vf6, 0x0(%2)
        " : : "r" (rows), "r" (in), "r" (out) : "memory");
#ifdef NONMATCHING
        in += 1;
        use(out++);
#else
        use(out);
        out++;
        in++;
#endif
    } while (--count > 0);
}
