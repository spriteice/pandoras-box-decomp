// differs: return
float sum(float a, float b, float c) {
#ifdef NONMATCHING
    return a + (b + c);
#else
    return (a + b) + c;
#endif
}
