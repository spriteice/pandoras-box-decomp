#ifndef GAME_ACTIONMAP_H
#define GAME_ACTIONMAP_H

#include "game/pad.h"

// A table sets the axis directly. Otherwise the scaled value is added.
struct AxisBinding {
    unsigned char value;            // 0x0  index in Pad::values
    unsigned char axis;             // 0x1
    unsigned char offset;           // 0x2  subtracted from the pad value
    unsigned char range;            // 0x3
    float base;                     // 0x4
    float scale;                    // 0x8
    const float *table;             // 0xC  replaces the calculation if set
};

enum ButtonBindingKind {
    BUTTON_HELD,
    BUTTON_PRESSED
};

struct ButtonBinding {
    unsigned char button;           // 0x0  bit in Pad::buttons
    unsigned char action;           // 0x1
    ButtonBindingKind kind;         // 0x4
};

struct SequenceBinding {
    unsigned int history;           // 0x0  see Pad::FindSequence
    unsigned char action;           // 0x4
};

struct AxisLimit {
    float minimum;                  // 0x0
    float maximum;                  // 0x4
    int unk8;                       // 0x8
};

struct ActionMapConfig {
    const AxisBinding *axisBindings; // 0x0
    int axisBindingCount;           // 0x4
    const ButtonBinding *buttonBindings; // 0x8
    int buttonBindingCount;         // 0xC
    const SequenceBinding *sequences; // 0x10
    int sequenceCount;              // 0x14
    const AxisLimit *axisLimits;    // 0x18
    unsigned int axisCount;         // 0x1C
};

// Turns the state of a pad into the game's actions.
struct Class_002BAFC0 {
    Pad *controller;                // 0x0
    const ActionMapConfig *config;  // 0x4
    float *axes;                    // 0x8
    float *previousAxes;            // 0xC
    unsigned int actions;           // 0x10
    unsigned int previousActions;   // 0x14
    unsigned int sequenceActions;   // 0x18  from the pad's button sequence

    Class_002BAFC0(Pad *pad, const ActionMapConfig *config);
    virtual ~Class_002BAFC0();
    // Read the axes and the actions.
    virtual void Slot2();
    void SetConfig(const ActionMapConfig *config);
};

#endif
