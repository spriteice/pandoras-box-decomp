#ifndef GAME_CLASS_002BA1B0_H
#define GAME_CLASS_002BA1B0_H

#include "game/heap.h"
#include "game/instanceRegistry.h"

// The DTre instance constructs this member with both links pointing to itself.
struct Class_002BA2A8 {
    Class_002BA2A8 *unk0;           // 0x0
    Class_002BA2A8 *unk4;           // 0x4
    unsigned int unk8;              // 0x8

    virtual ~Class_002BA2A8();
};

// Slot 4 of Class_002BA1D0 makes these.
struct Class_002BA210 : Class_002BEAD8 {
    Class_002BA2A8 unk18;           // 0x18

    virtual ~Class_002BA210();
};

// Slot 4 of Class_002BA170, registered as "AI1", makes these. It clears both
// addresses and sets both keys to -1.
struct Class_002BA1B0 : Class_002BEAD8 {
    Class_002BEAD8 *unk18;          // 0x18  instance found for unk28
    Class_002BA2A8 *unk1C;          // 0x1C  member of the DTre instance for unk3C
    char pad20[8];                  // 0x20
    int unk28;                      // 0x28  key, -1 for none
    char pad2C[0x10];               // 0x2C
    int unk3C;                      // 0x3C  key, -1 for none
    char pad40[0x40];               // 0x40
    int unk80;                      // 0x80  frame of the last lookup
    char pad84[0x38];               // 0x84

    virtual ~Class_002BA1B0();

    void *operator new(unsigned int size);
    void operator delete(void *object);
};

extern Pool *D_002FDE3C;            // pool of the objects
extern Class_002BEA98 *D_0029E208;  // the Class_002BA630, registered as "Sold"
extern Class_002BEA98 *D_0029CA00;  // the Class_002BA1D0, registered as "DTre"
extern int D_0032ED58;              // frame counter

extern "C" {
Pool *func_0018AE60(void);
void func_0018AED0(Class_002BA1B0 *object);
}

#endif
