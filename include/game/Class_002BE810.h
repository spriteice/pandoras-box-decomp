#ifndef GAME_CLASS_002BE810_H
#define GAME_CLASS_002BE810_H

#include "game/heap.h"

const unsigned int NAMED_OBJECT_COUNT = 128;

struct Class_002BE810;

extern Class_002BE810 *D_0032F1F8[NAMED_OBJECT_COUNT];
extern unsigned char D_0029BE0C; // Objects in the array
extern Pool *D_0029BE10;         // Pool of the objects

// A named object and the base of 11 classes. Its constructor enters it in the
// array, where it stays. Slot3 returns the name.
struct Class_002BE810 {
    Class_002BE810();
    virtual ~Class_002BE810();
    virtual void *Slot2() = 0;
    virtual const char *Slot3() = 0;
    virtual void *Slot4() = 0;

    void operator delete(void *object) {
        func_0013DB18(D_0029BE10, object);
    }
};

extern "C" int func_00138778(Class_002BE810 *object);
extern "C" int func_001387C0(const char *name);
extern "C" void *func_00138870(signed char index);
extern "C" const char *func_001388B0(signed char index);
extern "C" void *func_001388F0(signed char index);
extern "C" void func_00138930(void);

#endif
