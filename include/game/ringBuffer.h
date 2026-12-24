#ifndef GAME_RINGBUFFER_H
#define GAME_RINGBUFFER_H

#include "game/assert.h"

extern "C" void *memcpy_asm(void *dst, const void *src, int n);

// The class and method names are second-hand (docs/status.md). The field names
// are ours.
struct ringBuffer {
    char *buffer;                   // 0x0
    int unk4;                       // 0x4
    int read;                       // 0x8
    int size;                       // 0xC
    int count;                      // 0x10

    char *GetBytes(int n, char *dst);
};

#endif
