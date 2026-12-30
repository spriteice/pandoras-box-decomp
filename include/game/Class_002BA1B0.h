#ifndef GAME_CLASS_002BA1B0_H
#define GAME_CLASS_002BA1B0_H

#include "game/heap.h"
#include "game/instanceRegistry.h"

struct Class_002BEAD8 {
    char pad0[0x14];                // 0x0

    virtual ~Class_002BEAD8();
};

// Slot 4 of Class_002BA170, registered as "AI1", makes these. It clears both
// addresses and sets both keys to -1.
struct Class_002BA1B0 : Class_002BEAD8 {
    int unk18;                      // 0x18  address found for unk28
    int unk1C;                      // 0x1C  address found for unk3C, plus 0x18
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
// The address stored for the key with its top bit cleared, or 0. If `load` is set,
// a missing key is loaded first.
int func_00182BD8(Class_002BEA98 *registry, int key, int load);
Pool *func_0018AE60(void);
void func_0018AED0(Class_002BA1B0 *object);
}

#endif
