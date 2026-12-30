#ifndef GAME_PAD_H
#define GAME_PAD_H

#include "game/assert.h"

const int PAD_COUNT = 2;

const unsigned int PAD_TRIANGLE = 0x10;
const unsigned int PAD_CIRCLE = 0x20;
const unsigned int PAD_CROSS = 0x40;
const unsigned int PAD_SQUARE = 0x80;
const unsigned int PAD_SELECT = 0x100;
const unsigned int PAD_L3 = 0x200;
const unsigned int PAD_START = 0x800;

// Indices of the motors for Pad::SetValue.
const int PAD_MOTOR_1 = 0x14;
const int PAD_MOTOR_2 = 0x15;

// Indices of the stick axes in the values of a pad.
const int PAD_LEFT_X = 0x10;
const int PAD_LEFT_Y = 0x11;
const int PAD_RIGHT_X = 0x12;
const int PAD_RIGHT_Y = 0x13;

const int PAD_BUTTON_COUNT = 0x10;
const int PAD_PRESSURE_COUNT = 12;
const int PAD_STICK_COUNT = 2;
const int PAD_VALUE_COUNT = 0x16;

// The kinds of controller.
const int PAD_TYPE_NONE = 0;
const int PAD_TYPE_1 = 1;
const int PAD_TYPE_7 = 7;

struct Pad;

struct PadStick {
    float smoothX;                  // 0x0
    float smoothY;                  // 0x4
    float angleDegrees;             // 0x8
    float magnitude;                // 0xC
    float directionX;               // 0x10
    float directionY;               // 0x14
    float x;                        // 0x18
    float y;                        // 0x1C

    PadStick();
    // Smooth both axes and scale the direction by the magnitude.
    void Update(Pad *pad, int xIndex, int yIndex);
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
    unsigned int history;           // 0x30  shifts by three on a reading with new presses
    int sequenceFound;              // 0x34
    PadStick sticks[PAD_STICK_COUNT]; // 0x38
    int socket;                     // 0x78
    int setupStep;                  // 0x7C
    int motorWord;                  // 0x80  last sent, set to -1 on disconnect
    int buttonProfileResult;        // 0x84
    unsigned char buttonProfile[4]; // 0x88
    int vibrationProfileResult;     // 0x8C
    // The library copies a variable number of bytes. This is the space up to the buffer.
    unsigned char vibrationProfile[0x30]; // 0x90
    char buffer[0x100];             // 0xC0  for the pad library

    Pad();
    // Let go of every button and centre the sticks.
    void Reset();
    // Set a value and its bit in the buttons. The value for the first motor
    // becomes 0 or 1.
    void SetValue(int index, unsigned char value);
    // Add the buttons that went down to the history.
    void UpdateHistory();
    // Once any sequence matches, all tests succeed until UpdateHistory clears the flag.
    int FindSequence(unsigned int sequence);
    void Open(int port, int slot);
    void Disconnect();
    // Read the buttons and sticks and send the motors' values.
    void Read();

    // The assert pads the branch without a table in the action map and
    // the join after the first angle fold in PadStick::Update.
    unsigned char Value(int index) {
        GAME_ASSERT();
        return values[index];
    }

    // Only the order in func_0017C398 shows the assert. Without it the loop
    // counter advances before the first stick update.
    PadStick &Stick(int index) {
        GAME_ASSERT();
        return sticks[index];
    }

    // The assert pads the join after the button value choice in Read.
    unsigned int Held(int index) {
        GAME_ASSERT();
        return buttons & (1u << index);
    }

    // The assert pads the end of the pressed case in the action map.
    unsigned int PressedIndex(int index) {
        GAME_ASSERT();
        return buttons & (buttons ^ previous) & (1u << index);
    }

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

// Index in values for each pressure byte in the library's data.
extern const int D_0029C610[PAD_PRESSURE_COUNT];
// The buttons held on either pad, now and at the reading before.
extern unsigned int D_0029C600;
extern unsigned int D_0029C604;
extern Pad D_002FD9C0[PAD_COUNT];

// The sound group, func_0021EBF8 and func_0021F638 all add the offset of pad 1
// separately. With a literal subscript the compiler folds it into the address.
static inline Pad &PadAt(int index) {
    return D_002FD9C0[index];
}

extern "C" {
// Read the buttons of both pads.
void func_0017BE48(void);
// Start the pad library and open both pads.
void func_0017BFF0(void);
// Close both pads and end the pad library.
void func_0017C050(void);
// Read both pads and their sticks.
void func_0017C398(void);
}

#endif
