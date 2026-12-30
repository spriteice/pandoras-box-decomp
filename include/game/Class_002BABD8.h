#ifndef GAME_CLASS_002BABD8_H
#define GAME_CLASS_002BABD8_H

#include "game/Class_002C03A8.h"
#include "game/assert.h"
#include "game/libc.h"

const unsigned int SCRATCHPAD_ADDRESS = 0x70000000;
const int SCRATCHPAD_SETTINGS = 8;
extern int D_0029C300;             // identifies the current use of the scratchpad
extern unsigned int D_0029C794;    // bytes in use by settings
extern unsigned char *D_0029C798;  // scratchpad base

// Only the order of the stores in func_00180090 shows an inline function here.
inline void SetScratchpadUse(int use) {
    D_0029C300 = use;
}

// A stream over the bytes of one setting in the scratchpad.
struct Class_002BABD8 : Class_002C03A8 {
    unsigned short position;       // 0x8
    unsigned short size;           // 0xA
    unsigned char *bytes;          // 0xC

    Class_002BABD8(Class_002C03A8 *input, unsigned int length) : Class_002C03A8(0) {
        position = 0;
        size = length;
        D_0029C798 = reinterpret_cast<unsigned char *>(SCRATCHPAD_ADDRESS);
        SetScratchpadUse(SCRATCHPAD_SETTINGS);
        bytes = D_0029C798 + D_0029C794;
        input->Transfer(bytes, length);
        D_0029C794 += size;
    }
    virtual ~Class_002BABD8() {
        D_0029C794 -= size;
    }
    virtual void Transfer(void *data, unsigned int length) {
        // Only the order shows this assert.
        GAME_ASSERT();
        memcpy(data, bytes + position, length);
        position += length;
    }
    virtual unsigned char PeekByte() {
        return bytes[position];
    }
};

#endif
