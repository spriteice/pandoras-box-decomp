#include "game/padLibrary.h"
#include "game/pad.h"

const int PRESSURE_COUNT = 12;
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
    values[0x10] = PAD_CENTRE;
    values[0x11] = PAD_CENTRE;
    values[0x12] = PAD_CENTRE;
    values[0x13] = PAD_CENTRE;
}

void Pad::UpdateHistory() {
    unsigned int pressed = buttons & (buttons ^ previous) & 0xFFFF;
    if ((pressed & 0x200) || sequenceFound) {
        sequenceFound = 0;
        history = 0;
    } else if (pressed) {
        history = history * 8 | pressed;
    }
}

int Pad::FindSequence(int sequence) {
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
                values[i] = buttons & (1 << i) ? 0xFF : 0;
            }
            if (count >= 3) {
                values[0x10] = data[4];
                values[0x11] = data[5];
                values[0x12] = data[2];
                values[0x13] = data[3];
            }
            if (count >= 7) {
                for (int i = 0; i < PRESSURE_COUNT; i++) {
                    values[D_0029C610[i]] = data[6 + i];
                }
            }
            if (vibrationProfileResult) {
                int motor1 = (int)(vibrationStrength * values[PAD_MOTOR_1]);
                if (motor1 > 1) {
                    motor1 = 1;
                }
                if (motor1 < 0) {
                    motor1 = 0;
                }
                int motor2 = (int)(vibrationStrength * values[PAD_MOTOR_2]);
                if (motor2 > 0xFF) {
                    motor2 = 0xFF;
                }
                if (motor2 < 0) {
                    motor2 = 0;
                }
                int word = motor2 * 2 | motor1;
                if (word != motorWord) {
                    unsigned char profile = 3;
                    unsigned char bytes[2];
                    bytes[0] = word;
                    bytes[1] = word >> 8;
                    if (sceVibSetActParam(socket, 1, &profile, 2, bytes) == 1) {
                        motorWord = word;
                    }
                }
            }
            values[PAD_MOTOR_1] = 0;
            values[PAD_MOTOR_2] = 0;
            break;
        }
        }
        break;
    }
}

PadStick::PadStick() {
    unk0 = unk4 = unk8 = unkC = unk10 = unk14 = 0.0f;
}
