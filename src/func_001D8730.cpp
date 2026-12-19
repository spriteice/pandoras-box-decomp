#include "game/unknown.h"

// Maps kind to a small count through a jump table biased by 3; kinds 10 and
// 11 scale D_00302924. The first argument is unused. Matches with ee-gcc
// 2.95.3-136 -Os -G0 -fno-exceptions.
int func_001D8730(void *self, int kind) {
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
