#ifndef GAME_ACTIONMAP_H
#define GAME_ACTIONMAP_H

#include "game/pad.h"

struct ActionMapConfig {
    char pad0[0x1C];                // 0x0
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
    // Read the axes and the actions. Still in assembly.
    virtual void Slot2();
    void SetConfig(const ActionMapConfig *config);
};

#endif
