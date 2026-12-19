// differs: call
extern void first();
extern void second();

void pair() {
#ifdef NONMATCHING
    second();
    first();
#else
    first();
    second();
#endif
}
