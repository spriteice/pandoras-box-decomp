#ifndef GAME_VIBRATION_H
#define GAME_VIBRATION_H

#include "game/pad.h"

const int VIBRATION_INPUT_COUNT = 4;
const int VIBRATION_MODULATOR_COUNT = 4;

// What a modulator changes.
const unsigned int VIBRATE_FREQUENCY_1 = 1;
const unsigned int VIBRATE_AMPLITUDE_1 = 2;
const unsigned int VIBRATE_OFFSET_1 = 4;
const unsigned int VIBRATE_FREQUENCY_2 = 8;
const unsigned int VIBRATE_AMPLITUDE_2 = 0x10;
const unsigned int VIBRATE_OFFSET_2 = 0x20;

enum VibrationStage {
    VIBRATION_OFF,
    VIBRATION_ATTACK,
    VIBRATION_DECAY,
    VIBRATION_SUSTAIN,
    VIBRATION_RELEASE
};

// The kinds of wave, for func_0017B288.
enum VibrationWaveKind {
    VIBRATION_WAVE_OFF,
    VIBRATION_WAVE_CONSTANT,
    VIBRATION_WAVE_SINE,
    VIBRATION_WAVE_SQUARE,
    VIBRATION_WAVE_TRIANGLE,
    VIBRATION_WAVE_RISING,
    VIBRATION_WAVE_FALLING
};

// The wave of one motor.
struct MotorWave {
    float frequency;                // 0x0
    float amplitude;                // 0x4
    float phase;                    // 0x8  where the wave starts, 0 to 1
    float offset;                   // 0xC
    unsigned int kind;              // 0x10  see func_0017B288
};

// The part of the parameters that an update copies and changes.
struct VibrationWaves {
    MotorWave motor1;               // 0x0
    MotorWave motor2;               // 0x14
    float attack;                   // 0x28  seconds
    float decay;                    // 0x2C  seconds
    float sustain;                  // 0x30  the level while held
    float release;                  // 0x34  seconds
};

// The selected parameters use (input + bias) * scale as an addend or factor.
struct VibrationModulator {
    unsigned int targets;           // 0x0
    int input;                      // 0x4  negative if unused
    float bias;                     // 0x8
    float scale;                    // 0xC
    int multiply;                   // 0x10
};

struct VibrationParams {
    VibrationWaves waves;           // 0x0
    VibrationModulator modulators[VIBRATION_MODULATOR_COUNT]; // 0x38
};

// The vibration of a pad, with an envelope over the wave of the second motor.
struct Vibration {
    Pad *controller;                // 0x0
    const VibrationParams *params;  // 0x4
    float time;                     // 0x8
    float phase1;                   // 0xC
    float phase2;                   // 0x10
    float inputs[VIBRATION_INPUT_COUNT]; // 0x14
    int held;                       // 0x24
    VibrationStage stage;           // 0x28

    Vibration(Pad *pad);
    // Start the envelope at its attack.
    void Start(const VibrationParams *params);
    void SetInput(int index, float value);
    // Stop holding. The next update in the sustain stage starts the release.
    void Release();
    // Advance by one frame and send the motors' values to the pad.
    void Update();
};

// The default waves are constant on motor 1 and square on motor 2.
// Input 0 scales both amplitudes and the offset of motor 2.
extern VibrationParams D_0029C570;

extern "C" {
// The value of a wave at a phase from 0 to 1.
float func_0017B288(unsigned int kind, float phase);
// Sine approximation in radians.
float func_00183A00(float x);
}

#endif
