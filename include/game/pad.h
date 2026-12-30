#ifndef GAME_PAD_H
#define GAME_PAD_H

#include "game/assert.h"

const int PAD_COUNT = 2;

const unsigned int PAD_TRIANGLE = 0x10;
const unsigned int PAD_CIRCLE = 0x20;
const unsigned int PAD_CROSS = 0x40;
const unsigned int PAD_SQUARE = 0x80;
const unsigned int PAD_SELECT = 0x100;
const unsigned int PAD_START = 0x800;

// Indices of the motors for func_0017BF20.
const int PAD_MOTOR_1 = 0x14;
const int PAD_MOTOR_2 = 0x15;

struct Pad {
    char pad0[0x10];                // 0x0
    unsigned char values[0x16];     // 0x10  buttons, stick axes and motors
    char pad26[2];                  // 0x26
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

    // Masked buttons that went down since the last reading. Only the load order
    // shows the assert. Without it the sound group reads previous before buttons.
    unsigned int Pressed(unsigned int mask) {
        GAME_ASSERT();
        return buttons & (buttons ^ previous) & mask;
    }
};

extern Pad D_002FD9C0[PAD_COUNT];

// The sound group, func_0021EBF8 and func_0021F638 all add the offset of pad 1
// separately. With a literal subscript the compiler folds it into the address.
static inline Pad &PadAt(int index) {
    return D_002FD9C0[index];
}

extern "C" {
// Close both pads and end the pad library.
void func_0017C050(void);
// Read both pads.
void func_0017C398(void);
// Set the value of an index and its bit in the buttons. The value for the first motor
// becomes 0 or 1.
void func_0017BF20(Pad *pad, int index, unsigned char value);
}

#endif
