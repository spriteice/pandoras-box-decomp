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

// Indices of the stick axes in the values of a pad.
const int PAD_AXIS_FIRST = 0x10;
const int PAD_BUTTON_COUNT = 0x10;
const int PAD_STICK_COUNT = 2;
const int PAD_VALUE_COUNT = 0x16;

// The kinds of controller.
const int PAD_TYPE_NONE = 0;
const int PAD_TYPE_1 = 1;
const int PAD_TYPE_7 = 7;

struct PadStick {
    float unk0;                     // 0x0
    float unk4;                     // 0x4
    float unk8;                     // 0x8
    float unkC;                     // 0xC
    float unk10;                    // 0x10
    float unk14;                    // 0x14
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C

    PadStick();
};

struct Pad {
    int port;                       // 0x0
    int slot;                       // 0x4
    int type;                       // 0x8
    float vibrationStrength;        // 0xC  scales both motors
    unsigned char values[PAD_VALUE_COUNT]; // 0x10  buttons, stick axes and motors
    char pad26[2];                  // 0x26
    unsigned int buttons;           // 0x28  held now
    unsigned int previous;          // 0x2C  held at the reading before
    int history;                    // 0x30  the last buttons pressed, three bits apart
    int sequenceFound;              // 0x34
    PadStick sticks[PAD_STICK_COUNT]; // 0x38
    int socket;                     // 0x78
    int setupStep;                  // 0x7C
    int motorWord;                  // 0x80  last sent, -1 for none
    int buttonProfileResult;        // 0x84
    unsigned char buttonProfile[4]; // 0x88
    int vibrationProfileResult;     // 0x8C
    unsigned char vibrationProfile[4]; // 0x90
    char pad94[0x2C];               // 0x94
    char buffer[0x100];             // 0xC0  for the pad library

    Pad();
    // Let go of every button and centre the sticks.
    void Reset();
    // Add the buttons that went down to the history.
    void UpdateHistory();
    // Whether the history has been the given one since the last reset of it.
    int FindSequence(int sequence);
    void Disconnect();
    // Read the buttons and sticks and send the motors' values.
    void Read();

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

// The value of each pressure byte, in the order of the library's data.
extern const int D_0029C610[12];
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
