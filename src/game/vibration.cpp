#include "game/timeStep.h"
#include "game/vibration.h"

Vibration::Vibration(Pad *pad) : pad(pad), params(&D_0029C570), stage(VIBRATION_OFF) {
    for (int i = 0; i < VIBRATION_INPUT_COUNT; i++) {
        inputs[i] = 0.0f;
    }
}

void Vibration::Start(const VibrationParams *params) {
    this->params = params;
    time = 0.0f;
    stage = VIBRATION_ATTACK;
    held = 1;
    phase1 = params->waves.motor1.phase;
    phase2 = params->waves.motor2.phase;
}

void Vibration::SetInput(int index, float value) {
    inputs[index] = value;
}

void Vibration::Release() {
    held = 0;
}

float func_0017B288(unsigned int kind, float phase) {
    switch (kind) {
    case 0:
    default:
        return 0.0f;
    case 1:
        return 1.0f;
    case 2:
        return func_00183A00(phase * 3.141592f) * 2.0f;
    case 3:
        return phase < 0.5f ? 1.0f : 0.0f;
    case 4:
        return phase < 0.5f ? phase : 1.0f - phase;
    case 5:
        return phase;
    case 6:
        return 1.0f - phase;
    }
}

// If the stage is now off, the target becomes 0.
static inline void Modulate(float &target, float value, int multiply, int stage) {
    if (multiply) {
        target *= value;
    } else {
        target += value;
    }
    if (stage == VIBRATION_OFF) {
        target = 0.0f;
    }
}

// Advance a phase and keep it between 0 and 1.
static inline void AdvancePhase(float &phase, float frequency) {
    phase += frequency * D_0029C64C;
    while (phase > 1.0f) {
        phase -= 1.0f;
    }
    while (phase < 0.0f) {
        phase += 1.0f;
    }
}

void Vibration::Update() {
    if (stage == VIBRATION_OFF) {
        return;
    }
    time += D_0029C64C;
    VibrationWaves waves = params->waves;
    float level = 0.0f;
    switch (stage) {
    case VIBRATION_ATTACK:
        if (time < waves.attack) {
            level = time / waves.attack;
            break;
        }
        stage = VIBRATION_DECAY;
    case VIBRATION_DECAY:
        if (time < waves.attack + waves.decay) {
            level = (waves.sustain - 1.0f) * (time - waves.attack) / waves.decay + 1.0f;
        } else {
            stage = VIBRATION_SUSTAIN;
        }
        break;
    case VIBRATION_SUSTAIN:
        if (held) {
            level = waves.sustain;
            time = waves.attack + waves.decay;
            break;
        }
        stage = VIBRATION_RELEASE;
    case VIBRATION_RELEASE: {
        float start = waves.attack + waves.decay;
        if (time < start + waves.release) {
            level = waves.sustain + (0.0f - waves.sustain) * (time - start) / waves.release;
        } else {
            stage = VIBRATION_OFF;
            level = 0.0f;
        }
        break;
    }
    }
    waves.motor2.amplitude *= level;

    for (int i = 0; i < VIBRATION_MODULATOR_COUNT; i++) {
        const VibrationModulator &modulator = params->modulators[i];
        if (modulator.input < 0) {
            continue;
        }
        float value = (inputs[modulator.input] + modulator.bias) * modulator.scale;
        if (modulator.targets & VIBRATE_FREQUENCY_1) {
            Modulate(waves.motor1.frequency, value, modulator.multiply, stage);
        }
        if (modulator.targets & VIBRATE_AMPLITUDE_1) {
            Modulate(waves.motor1.amplitude, value, modulator.multiply, stage);
        }
        if (modulator.targets & VIBRATE_OFFSET_1) {
            Modulate(waves.motor1.offset, value, modulator.multiply, stage);
        }
        if (modulator.targets & VIBRATE_FREQUENCY_2) {
            Modulate(waves.motor2.frequency, value, modulator.multiply, stage);
        }
        if (modulator.targets & VIBRATE_AMPLITUDE_2) {
            Modulate(waves.motor2.amplitude, value, modulator.multiply, stage);
        }
        if (modulator.targets & VIBRATE_OFFSET_2) {
            Modulate(waves.motor2.offset, value, modulator.multiply, stage);
        }
    }

    AdvancePhase(phase1, waves.motor1.frequency);
    func_0017BF20(pad, PAD_MOTOR_1,
                  (unsigned int)(func_0017B288(waves.motor1.kind, phase1) * waves.motor1.amplitude
                                 + waves.motor1.offset));
    AdvancePhase(phase2, waves.motor2.frequency);
    func_0017BF20(pad, PAD_MOTOR_2,
                  (int)(func_0017B288(waves.motor2.kind, phase2) * waves.motor2.amplitude
                        + waves.motor2.offset));
}
