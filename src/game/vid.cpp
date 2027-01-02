#include "game/vid.h"
#include "game/unknown.h"

// vid: video. The flip itself, func_00183360, is still in assembly.
// Matches with ee-gcc 2.95.3-136 -Os -G0 -fno-exceptions.
void vid::Flip() {
    func_00183360();
}
