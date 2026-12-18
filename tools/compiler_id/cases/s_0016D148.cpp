// @addr 0x16D148 @size 0x58
// Switch: cases share a three-operand EE mult tail; u16 arguments.
// The original pads the final label to 8 bytes with a nop: the compiler
// aligns the first label after a loop statement, so the source had one in
// the default case, most likely a debug macro compiled out to an empty
// `do {} while (0)` (docs/compiler-survey.md#branch-target-alignment).
extern "C" char *func_0016D148(char *p, unsigned short type, unsigned short n) {
    switch (type) {
    case 0:
    case 1:
    case 2:
    case 3:
        p += n * 2;
        break;
    case 4:
        p += n * 26;
        break;
    case 5:
    case 6:
    case 7:
        p += n * 24;
        break;
    default:
        do {
        } while (0);
        break;
    }
    return p;
}
