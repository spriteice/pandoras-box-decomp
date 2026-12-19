// differs: call
extern void observe(int *);

void update(int *p) {
#ifdef NONMATCHING
    observe(p);
    *p = 1;
#else
    *p = 1;
    observe(p);
#endif
}
