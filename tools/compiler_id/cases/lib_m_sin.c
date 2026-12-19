// @addr 0x287378 @size 0xF8
// Double high-word comparisons and dispatch on the reduced quadrant.
extern double __kernel_sin(double x, double tail, int reduced);
extern double __kernel_cos(double x, double tail);
extern int __ieee754_rem_pio2(double x, double *parts);

double sin(double x) {
    union {
        double value;
        struct {
            unsigned int low;
            int high;
        } words;
    } bits;
    int magnitude;
    double parts[2];
    bits.value = x;
    magnitude = bits.words.high & 0x7fffffff;
    if (magnitude <= 0x3fe921fb) {
        return __kernel_sin(x, 0.0, 0);
    }
    if (magnitude >= 0x7ff00000) {
        return x - x;
    }
    switch (__ieee754_rem_pio2(x, parts) & 3) {
    case 0:
        return __kernel_sin(parts[0], parts[1], 1);
    case 1:
        return __kernel_cos(parts[0], parts[1]);
    case 2:
        return -__kernel_sin(parts[0], parts[1], 1);
    default:
        return -__kernel_cos(parts[0], parts[1]);
    }
}
