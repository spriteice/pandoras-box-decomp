#include "game/math.h"
#include "game/timeStep.h"
#include "game/vibration.h"

Vibration::Vibration(Pad *pad) : controller(pad), params(&D_0029C570), stage(VIBRATION_OFF) {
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
    case VIBRATION_WAVE_OFF:
    default:
        return 0.0f;
    case VIBRATION_WAVE_CONSTANT:
        return 1.0f;
    case VIBRATION_WAVE_SINE:
        return func_00183A00(phase * 3.141592f * 2.0f);
    case VIBRATION_WAVE_SQUARE:
        return phase < 0.5f ? 1.0f : 0.0f;
    case VIBRATION_WAVE_TRIANGLE:
        return phase < 0.5f ? phase : 1.0f - phase;
    case VIBRATION_WAVE_RISING:
        return phase;
    case VIBRATION_WAVE_FALLING:
        return 1.0f - phase;
    }
}

// A modulator that adds has a factor of 1, one that multiplies adds 0. Both are 0
// once the vibration is off.
static inline void Modulate(float &target, float factor, float add) {
    target = target * factor + add;
}

void Vibration::Update() {
    if (stage == VIBRATION_OFF) {
        return;
    }
    VibrationWaves waves = params->waves;
    time += D_0029C64C;
    float level = 0.0f;
    switch (stage) {
    case VIBRATION_ATTACK:
        if (time < waves.attack) {
            level = time / waves.attack;
            break;
        }
        stage = VIBRATION_DECAY;
        // Fall through.
    case VIBRATION_DECAY:
        if (time < waves.attack + waves.decay) {
            level = (waves.sustain - 1.0f) * ((time - waves.attack) / waves.decay) + 1.0f;
        } else {
            // The first frame of sustain still has a level of zero.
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
        // Fall through.
    case VIBRATION_RELEASE: {
        float start = waves.attack + waves.decay;
        if (time < start + waves.release) {
            level = waves.sustain + (0.0f - waves.sustain) * ((time - start) / waves.release);
            break;
        }
        stage = VIBRATION_OFF;
        // Fall through.
    }
    case VIBRATION_OFF:
        level = 0.0f;
        break;
    }
    waves.motor2.amplitude *= level;

    const VibrationModulator *modulator = params->modulators;
    for (int i = VIBRATION_MODULATOR_COUNT; i; i--, modulator++) {
        if (modulator->input < 0) {
            continue;
        }
        float value = (inputs[modulator->input] + modulator->bias) * modulator->scale;
        unsigned int targets = modulator->targets;
        float factor, add;
        if (stage == VIBRATION_OFF) {
            factor = add = 0.0f;
        } else if (!modulator->multiply) {
            factor = 1.0f;
            add = value;
        } else {
            factor = value;
            add = 0.0f;
        }
        // The padded label after the change to the first frequency shows the assert.
        GAME_ASSERT();
        if (targets & VIBRATE_FREQUENCY_1) {
            Modulate(waves.motor1.frequency, factor, add);
        }
        if (targets & VIBRATE_AMPLITUDE_1) {
            Modulate(waves.motor1.amplitude, factor, add);
        }
        if (targets & VIBRATE_OFFSET_1) {
            Modulate(waves.motor1.offset, factor, add);
        }
        if (targets & VIBRATE_FREQUENCY_2) {
            Modulate(waves.motor2.frequency, factor, add);
        }
        if (targets & VIBRATE_AMPLITUDE_2) {
            Modulate(waves.motor2.amplitude, factor, add);
        }
        if (targets & VIBRATE_OFFSET_2) {
            Modulate(waves.motor2.offset, factor, add);
        }
    }

    float step = waves.motor1.frequency * D_0029C64C;
    phase1 += step;
    while (phase1 >= 1.0f) {
        phase1 -= 1.0f;
    }
    while (phase1 < 0.0f) {
        phase1 += 1.0f;
    }
    unsigned int value1 = (unsigned int)(func_0017B288(waves.motor1.kind, phase1)
                                         * waves.motor1.amplitude + waves.motor1.offset);
    // Only the order shows the assert. Without it the arguments of the wave and the
    // pad call are prepared in another order. Motor 2 has none.
    GAME_ASSERT();
    controller->SetValue(PAD_MOTOR_1, value1);

    step = waves.motor2.frequency * D_0029C64C;
    phase2 += step;
    while (phase2 >= 1.0f) {
        phase2 -= 1.0f;
    }
    while (phase2 < 0.0f) {
        phase2 += 1.0f;
    }
    int value2 = (int)(func_0017B288(waves.motor2.kind, phase2)
                       * waves.motor2.amplitude + waves.motor2.offset);
    controller->SetValue(PAD_MOTOR_2, value2);
}
