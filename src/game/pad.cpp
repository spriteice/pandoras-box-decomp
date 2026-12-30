#include "game/padLibrary.h"
#include "game/pad.h"

const int PAD_CENTRE = 0x80;

Pad::Pad() {
    Reset();
    vibrationStrength = 1.0f;
}

void Pad::Reset() {
    buttons = 0;
    previous = 0;
    history = 0;
    for (int i = 0; i < PAD_VALUE_COUNT; i++) {
        values[i] = 0;
    }
    values[PAD_LEFT_X] = PAD_CENTRE;
    values[PAD_LEFT_Y] = PAD_CENTRE;
    values[PAD_RIGHT_X] = PAD_CENTRE;
    values[PAD_RIGHT_Y] = PAD_CENTRE;
}

void Pad::UpdateHistory() {
    unsigned int down = (buttons ^ previous) & buttons;
    unsigned short pressed = down;

    if ((pressed & PAD_L3) || sequenceFound) {
        history = 0;
        sequenceFound = 0;
    } else if (pressed) {
        history = (history << 3) | pressed;
    }
}

int Pad::FindSequence(unsigned int sequence) {
    if (sequence == history) {
        sequenceFound = 1;
    }
    return sequenceFound;
}

void Pad::Disconnect() {
    Reset();
    type = PAD_TYPE_NONE;
    setupStep = 0;
    motorWord = -1;
}

static inline int MotorLevel(int value, int maximum) {
    // Only the order shows the assert. Without it the second motor is read first.
    GAME_ASSERT();
    value = value >? 0;
    return value > maximum ? maximum : value;
}

void Pad::Read() {
    previous = buttons;
    switch (scePad2GetState(socket)) {
    case 0:
        Disconnect();
        break;
    case 1:
        switch (setupStep) {
        case 0:
            buttonProfileResult = scePad2GetButtonProfile(socket, buttonProfile);
            type = buttonProfile[0] == 0xFF ? PAD_TYPE_7 : PAD_TYPE_1;
            vibrationProfileResult = sceVibGetProfile(socket, vibrationProfile);
            setupStep++;
            break;
        case 1: {
            unsigned char data[32];
            int count = scePad2Read(socket, data);
            if (count < 0) {
                break;
            }
            buttons = (data[0] << 8 | data[1]) ^ 0xFFFF;
            for (int i = 0; i < PAD_BUTTON_COUNT; i++) {
                values[i] = Held(i) ? 0xFF : 0;
            }
            if (count >= 3) {
                values[PAD_LEFT_X] = data[4];
                values[PAD_LEFT_Y] = data[5];
                values[PAD_RIGHT_X] = data[2];
                values[PAD_RIGHT_Y] = data[3];
            }
            if (count >= 7) {
                for (int i = 0; i < PAD_PRESSURE_COUNT; i++) {
                    values[D_0029C610[i]] = data[6 + i];
                }
            }
            if (vibrationProfileResult) {
                int motor1 = MotorLevel((int)(vibrationStrength * values[PAD_MOTOR_1]), 1);
                int motor2 = MotorLevel((int)(vibrationStrength * values[PAD_MOTOR_2]), 0xFF);
                unsigned int word = motor2 * 2 | motor1;
                // Without this assert the old word is read before the new one is packed.
                GAME_ASSERT();
                if (motorWord != word) {
                    unsigned char param = 3;
                    unsigned char bytes[2];
                    bytes[0] = word;
                    bytes[1] = word >> 8;
                    if (sceVibSetActParam(socket, sizeof(param), &param, sizeof(bytes), bytes) == 1) {
                        motorWord = word;
                    }
                }
                values[PAD_MOTOR_1] = 0;
                values[PAD_MOTOR_2] = 0;
            }
            break;
        }
        }
        break;
    case 2:
        break;
    default:
        // Without this assert the two early exits in step 1 start the next block.
        GAME_ASSERT();
        break;
    }
}

PadStick::PadStick() {
    smoothX = smoothY = angleDegrees = magnitude = directionX = directionY = 0.0f;
}
