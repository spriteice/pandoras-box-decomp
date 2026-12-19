// differs: return
bool inRange(int x) {
#ifdef NONMATCHING
    return x <= 37;
#else
    return x < 37;
#endif
}
