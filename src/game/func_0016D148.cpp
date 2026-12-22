#include "game/unknown.h"

// Advances p by n elements whose size depends on type, through a jump table.
// The original pads the label after the default case to 8 bytes: the
// compiler aligns the first label after a loop statement, so the source had
// one there, most likely a debug macro compiled out to an empty
// `do {} while (0)` (docs/compiler-survey.md#branch-target-alignment).
// Matches with ee-gcc 2.95.3-136 -Os -G0 -fno-exceptions.
char *func_0016D148(char *p, unsigned short type, unsigned short n) {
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
