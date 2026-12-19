// differs: return
struct Counters {
    volatile int value;
    volatile int status;
};

int read(Counters *p) {
#ifdef NONMATCHING
    (void)p->status;
#endif
    return p->value;
}
