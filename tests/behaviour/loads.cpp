// same
extern void begin();
extern int finish(int, int);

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
