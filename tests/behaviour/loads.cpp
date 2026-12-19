// same
extern void begin();
extern int finish(int, int);

// volatile makes each build keep its source order, so the code differs; the
// check treats the order of loads between two calls as unobservable.
int readPair(volatile int *pair) {
    begin();
#ifdef NONMATCHING
    int second = pair[1];
    int first = pair[0];
#else
    int first = pair[0];
    int second = pair[1];
#endif
    return finish(first, second);
}
