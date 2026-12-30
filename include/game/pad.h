#ifndef GAME_PAD_H
#define GAME_PAD_H

#include "game/assert.h"

const int PAD_COUNT = 2;

const unsigned int PAD_TRIANGLE = 0x10;
const unsigned int PAD_CIRCLE = 0x20;
const unsigned int PAD_CROSS = 0x40;
const unsigned int PAD_SQUARE = 0x80;

struct Pad {
    char pad0[0x28];                // 0x0
    unsigned int buttons;           // 0x28  held now
    unsigned int previous;          // 0x2C  held at the reading before
    char pad30[0x190];              // 0x30

    // The buttons of the mask that were let go since the last reading. The
    // assert shows in two padded labels of func_00189020, which matches with this
    // expression and not with `previous & ~buttons`.
    unsigned int Released(unsigned int mask) {
        GAME_ASSERT();
        return ((buttons | previous) ^ buttons) & mask;
    }

    // The buttons of the mask that went down since the last reading. Only the order shows
    // the assert. The update of the sound group loads `buttons` before `previous`.
    unsigned int Pressed(unsigned int mask) {
        GAME_ASSERT();
        return buttons & (buttons ^ previous) & mask;
    }
};

extern Pad D_002FD9C0[PAD_COUNT];

// The update of the sound group adds the pad's offset to the array in an instruction of
// its own, so the index is an argument there.
static inline Pad &PadAt(int index) {
    return D_002FD9C0[index];
}

// Read both pads.
extern "C" void func_0017C398(void);

#endif
