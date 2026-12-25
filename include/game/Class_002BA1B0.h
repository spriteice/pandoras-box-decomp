#ifndef GAME_CLASS_002BA1B0_H
#define GAME_CLASS_002BA1B0_H

#include "game/heap.h"

extern Pool *D_002FDE3C;            // pool of the objects

struct Class_002BA1B0 {
    char pad0[0xBC];                // 0x0

    void *operator new(unsigned int size);
    void operator delete(void *object);
};

struct Record_0018AED0 {
    char pad0[0x18];                // 0x0
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C
    char pad20[8];                  // 0x20
    int unk28;                      // 0x28
    char pad2C[0x10];               // 0x2C
    int unk3C;                      // 0x3C
    char pad40[0x40];               // 0x40
    int unk80;                      // 0x80
};

struct wadContext;
extern wadContext *D_0029E208;
extern wadContext *D_0029CA00;
extern int D_0032ED58;              // frame counter

extern "C" Pool *func_0017E9B8(unsigned int size);
extern "C" int func_00182BD8(wadContext *context, int key, int load);
extern "C" Pool *func_0018AE60(void);
extern "C" void func_0018AED0(Record_0018AED0 *record);

#endif
