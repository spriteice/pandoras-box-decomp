#include "game/math.h"
#include "game/padLibrary.h"
#include "game/pad.h"
#include "game/vector.h"

const int PAD_CENTRE = 0x80;

// A stick this far from its centre still counts as let go.
const float STICK_DEAD_ZONE = 0.33f;
const float STICK_PI = 3.141592f;

Pad::Pad() {
    Reset();
    vibrationStrength = 1.0f;
}

void func_0017BE48(void) {
    D_0029C604 = D_0029C600;
    D_0029C600 = 0;
    for (int i = 0; i < PAD_COUNT; i++) {
        Pad &pad = D_002FD9C0[i];
        pad.Read();
        pad.UpdateHistory();
        D_0029C600 |= pad.buttons;
    }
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

void Pad::SetValue(int index, unsigned char value) {
    // The assert pads the join after the motor's value is limited.
    GAME_ASSERT();
    if (index == PAD_MOTOR_1 && value) {
        value = 1;
    }
    values[index] = value;
    if (value) {
        buttons |= 1 << index;
    } else {
        buttons &= ~(1 << index);
    }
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

void func_0017BFF0(void) {
    scePad2Init(0);
    for (int i = 0; i < PAD_COUNT; i++) {
        D_002FD9C0[i].Open(i, 0);
    }
}

void func_0017C050(void) {
    for (int i = 0; i < PAD_COUNT; i++) {
        Pad &pad = D_002FD9C0[i];
        scePad2DeleteSocket(pad.socket);
    }
    scePad2End();
}

void Pad::Open(int newPort, int newSlot) {
    PadSocketParams params;
    // The assert shows in the order and the size. Without it the port is copied
    // once more.
    GAME_ASSERT();
    port = newPort;
    slot = newSlot;
    params.flags = 2;
    params.port = newPort;
    params.slot = newSlot;
    socket = scePad2CreateSocket(&params, buffer);
    setupStep = 0;
    type = PAD_TYPE_NONE;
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
    return value <? maximum;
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

void func_0017C398(void) {
    func_0017BE48();
    for (int i = 0; i < PAD_COUNT; i++) {
        Pad &pad = D_002FD9C0[i];
        pad.Stick(0).Update(&pad, PAD_LEFT_X, PAD_LEFT_Y);
        pad.Stick(1).Update(&pad, PAD_RIGHT_X, PAD_RIGHT_Y);
    }
}

PadStick::PadStick() {
    smoothX = smoothY = angleDegrees = magnitude = directionX = directionY = 0.0f;
}

void PadStick::Update(Pad *pad, int xIndex, int yIndex) {
    float newX = pad->Value(xIndex) / 255.0f * 2.0f - 1.0f;
    float newY = -(pad->Value(yIndex) / 255.0f * 2.0f - 1.0f);
    smoothX = newX + (smoothX - newX) * 0.5f;
    smoothY = newY + (smoothY - newY) * 0.5f;

    float angle = func_00183BF0(smoothX, smoothY) / STICK_PI * 180.0f;
    // Fold the angle into the eighth of a circle next to an axis.
    float folded = __builtin_fabsf(angle);
    if (folded > 90.0f) {
        folded = 180.0f - folded;
    }
    if (folded > 45.0f) {
        folded = 90.0f - folded;
    }
    float length = SquareRoot(smoothX * smoothX + smoothY * smoothY)
        * ((func_00183948(folded / 180.0f * STICK_PI) + 1.0f) * 0.5f);
    magnitude = (length - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE);
    magnitude = magnitude >? 0.0f;
    magnitude = magnitude <? 1.0f;

    // The assert pads the join after the direction update.
    GAME_ASSERT();
    if (magnitude > 0.0f) {
        angleDegrees = angle;
        float radians = angle / 180.0f * STICK_PI;
        directionX = func_00183A00(radians);
        directionY = func_00183948(radians);
    }
    x = directionX * magnitude;
    y = directionY * magnitude;
}
