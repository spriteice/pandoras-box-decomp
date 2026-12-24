// unsupported
void runMicroprogram() {
#ifdef NONMATCHING
    asm volatile("vcallms 0");
#endif
}
