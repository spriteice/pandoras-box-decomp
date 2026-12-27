// same
extern unsigned int initialMask();

unsigned int toggle(unsigned int value) {
    static unsigned int mask = initialMask();
#ifdef NONMATCHING
    return (value | mask) & ~(value & mask);
#else
    return value ^ mask;
#endif
}
