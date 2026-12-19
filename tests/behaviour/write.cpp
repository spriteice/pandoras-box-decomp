// differs: return
int read(volatile int *p) {
    int value = *p;
#ifdef NONMATCHING
    *p = value;
#endif
    return value;
}
