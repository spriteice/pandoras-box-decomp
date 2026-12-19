// differs: call
extern void send(int, int, int, int, int, int, int, int, int);

void sendSequence() {
#ifdef NONMATCHING
    send(1, 2, 3, 4, 5, 6, 7, 8, 10);
#else
    send(1, 2, 3, 4, 5, 6, 7, 8, 9);
#endif
}
