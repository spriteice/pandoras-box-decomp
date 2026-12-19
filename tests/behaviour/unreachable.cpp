// never ran
extern void record();

void sample(unsigned x) {
#ifdef NONMATCHING
    if (x * 2654435761u == 123456789u) {
        record();
    }
#else
    if (x * 2654435761u == 987654321u) {
        record();
    }
#endif
}
