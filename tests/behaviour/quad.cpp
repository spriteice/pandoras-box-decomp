// same
typedef unsigned int Quad __attribute__((mode(TI)));
extern Quad combine(Quad, Quad);

Quad mix(Quad *pair, Quad a, Quad b) {
#ifdef NONMATCHING
    pair[1] = b;
    pair[0] = a;
#else
    pair[0] = a;
    pair[1] = b;
#endif
    return combine(a, b);
}
