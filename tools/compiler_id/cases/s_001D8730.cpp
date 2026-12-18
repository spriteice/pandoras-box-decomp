// @addr 0x1D8730 @size 0x54
// Switch: biased jump table (cases 3-14), unused first argument.
extern int D_00302924;

extern "C" int func_001D8730(void *self, int kind) {
    switch (kind) {
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 9:
        return 1;
    case 14:
        return 2;
    case 10:
    case 11:
        return D_00302924 * 3;
    default:
        return 0;
    }
}
