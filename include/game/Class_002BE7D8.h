#ifndef GAME_CLASS_002BE7D8_H
#define GAME_CLASS_002BE7D8_H

#include "game/heap.h"
#include "game/libc.h"

// The grow operation copies four bytes per element. Their meaning is unknown.
struct Class_002C2C60 {
    unsigned int count;             // 0x0
    unsigned int *data;             // 0x4
    Heap *heap;                     // 0x8

    // Begin with an empty array on the supplied heap.
    Class_002C2C60(Heap *heap) : count(0), data(0), heap(heap) {}
    virtual ~Class_002C2C60() {}

    // Allocate on the array's heap and restore the caller's heap afterwards.
    unsigned int *Allocate(unsigned int length) {
        Heap *old = func_0013E090();
        if (old) {
            func_0013E0C0(heap ? heap : D_0032F198);
        }
        unsigned int *elements = length ? new unsigned int[length] : 0;
        if (old) {
            func_0013E0C0(old);
        }
        return elements;
    }
};

struct Class_002C2C48 : Class_002C2C60 {
    // Use the current heap by default, as in Class_002BF448.
    Class_002C2C48(Heap *heap = func_0013E090()) : Class_002C2C60(heap) {}

    // This class owns the elements.
    virtual ~Class_002C2C48() {
        delete[] data;
    }
};

struct Class_002BE7F0 : Class_002C2C48 {
    unsigned int capacity;          // 0x10
    unsigned int step;              // 0x14

    // No caller survives to show the initial sizes.
    Class_002BE7F0() : capacity(0), step(0) {}

    // Grow by at least one step. Only a nonempty array releases its old storage.
    virtual void Grow(unsigned int minimum) {
        capacity += minimum < step ? step : minimum;
        // Only the order shows the assert. The capacity store precedes
        // the count test.
        GAME_ASSERT();
        if (count) {
            unsigned int *elements = Allocate(capacity);
            memcpy(elements, data, count * sizeof(*data));
            delete[] data;
            data = elements;
        } else {
            data = Allocate(capacity);
        }
    }
};

// Only the scalar deletes are known for the two allocations.
struct Class_002BE7D8 {
    char pad0[4];                   // 0x0
    char *unk4;                     // 0x4
    char *unk8;                     // 0x8
    char padC[0x18];                // 0xC
    Class_002BE7F0 array;           // 0x24

    // No body survives. Constructing the member emits its table and Grow.
    Class_002BE7D8() {}
    virtual ~Class_002BE7D8();
};

#endif
