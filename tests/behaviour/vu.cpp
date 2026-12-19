// unsupported
void waitForVu() {
#ifdef NONMATCHING
    asm volatile("vnop");
#endif
}
