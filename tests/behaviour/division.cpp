// same
unsigned sample(unsigned x, unsigned align) {
    unsigned pad = 0;
#ifdef NONMATCHING
    if (align > 4) {
        unsigned over = x % align;
        pad = over ? align - over : 0;
    }
#else
    if (align < 5) {
        return pad;
    }
    pad = x % align;
    if (pad) {
        pad = align - pad;
    }
#endif
    return pad;
}
