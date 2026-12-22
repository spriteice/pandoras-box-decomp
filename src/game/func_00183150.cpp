#include "game/unknown.h"

// Returns 2 for four ids and 4 for every other, through a 59-entry jump
// table. Matches with ee-gcc 2.95.3-136 -Os -G0 -fno-exceptions.
int func_00183150(unsigned int id) {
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
