// @addr 0x16D148 @size 0x58
// Switch: cases share a three-operand EE mult tail; u16 arguments.
// NON-MATCHING (17/22): the original pads the final label to 8 bytes with a
// nop, which this compiler and both SN assemblers do not emit (see docs/compiler-survey.md).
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
    }
    return p;
}
