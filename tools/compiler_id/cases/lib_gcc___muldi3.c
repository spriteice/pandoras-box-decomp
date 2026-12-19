// @addr 0x283EB0 @size 0x60
// Split a 64-bit product into a widening multiply and two cross products.
typedef union {
    unsigned long value;
    struct {
        unsigned int low, high;
    } words;
} Pair;

unsigned long __muldi3(unsigned long a, unsigned long b) {
    Pair x, y, product;
    x.value = a;
    y.value = b;
    product.value = (unsigned long)x.words.low * y.words.low;
    product.words.high += x.words.low * y.words.high + x.words.high * y.words.low;
    return product.value;
}
