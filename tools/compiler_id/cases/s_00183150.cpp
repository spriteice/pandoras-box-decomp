// @addr 0x183150 @size 0x3C
// Switch: 59-entry jump table; explicit cases and the default both return 4.
extern "C" int func_00183150(unsigned int id) {
    switch (id) {
    case 0:
    case 1:
    case 48:
    case 49:
        return 4;
    case 2:
    case 10:
    case 50:
    case 58:
        return 2;
    default:
        return 4;
    }
}
