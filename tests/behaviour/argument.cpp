// differs: call
extern void send(int, int);

void pair(int a, int b) {
#ifdef NONMATCHING
    send(b, a);
#else
    send(a, b);
#endif
}
