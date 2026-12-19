// @addr 0x288D90 @size 0x38
// Clear a double's sign bit by updating only the high word.
double fabs(double x) {
    union {
        double value;
        struct {
            unsigned int low, high;
        } words;
    } bits;
    bits.value = x;
    bits.words.high &= 0x7fffffff;
    return bits.value;
}
