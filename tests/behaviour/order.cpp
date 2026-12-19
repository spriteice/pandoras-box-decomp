// same
unsigned combine(unsigned a, unsigned b, unsigned c) {
#ifdef NONMATCHING
    return a ^ (b ^ c);
#else
    return (a ^ b) ^ c;
#endif
}
