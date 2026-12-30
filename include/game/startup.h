#ifndef GAME_STARTUP_H
#define GAME_STARTUP_H

#include "game/file.h"
#include "game/heap.h"
#include "game/packet.h"

// Set and cleared when hardware timers 0 and 1 start.
extern int D_0029BE14;
extern unsigned long D_00303628;
extern unsigned long D_00303630;

struct Timers {
    unsigned int lastTimer0;        // 0x0  count at the last read
    unsigned int lastTimer1;        // 0x4

    Timers();
};
extern Timers D_002C7908;

const unsigned int TIMER0_COUNT = 0x10000000;
const unsigned int TIMER1_COUNT = 0x10000800;

// Extend the 16-bit counter by one wrap when the new count is lower.
// The elapsed time loses a wrap for every full 65,536 ticks between reads.
inline unsigned long ReadTimer0() {
    unsigned int now = *(volatile unsigned int *)TIMER0_COUNT;
    if (now < D_002C7908.lastTimer0) {
        D_00303628 += 0x10000;
    }
    D_002C7908.lastTimer0 = now;
    return D_00303628 + now;
}

// The same for timer 1.
inline unsigned long ReadTimer1() {
    unsigned int now = *(volatile unsigned int *)TIMER1_COUNT;
    if (now < D_002C7908.lastTimer1) {
        D_00303630 += 0x10000;
    }
    D_002C7908.lastTimer1 = now;
    return D_00303630 + now;
}

// What the sound module on the I/O processor needs to know. func_0017BC80 fills
// the last two fields.
struct SoundSetup {
    unsigned int device;            // 0x0
    void *buffer;                   // 0x4
    int unk8;                       // 0x8
    IopStatus *status;              // 0xC
    int statusSize;                 // 0x10
    int dualLayer;                  // 0x14
    int layerStart;                 // 0x18
};
extern SoundSetup D_003053D0;
// The 0x40 bytes the sound module gets as its buffer.
extern char *D_0029BE4C;

// The size is computed before the call for the heap, as in AllocateAligned.
inline Pool *CreatePool(unsigned int itemSize, unsigned int count) {
    return func_0013D910(func_0013E090(), itemSize, count, 0, 8);
}

// Pools of skip list nodes, one for each length. A node of length i + 1 has
// 0x10 + 4 * i bytes, and each pool starts with half as many as the last.
struct NodePools {
    unsigned int count;             // 0x0
    unsigned int items;             // 0x4
    Pool **pools;                   // 0x8

    void Init(unsigned int n, unsigned int first) {
        items = first;
        count = n;
        pools = (Pool **)AllocateAligned(n * sizeof(Pool *), 8);
        unsigned int itemCount = items;
        for (unsigned int i = 0; i < count; i++) {
            pools[i] = CreatePool(0x10 + i * 4, itemCount);
            itemCount >>= 1;
        }
    }
};
extern NodePools D_002C7920;
extern NodePools D_002C7930;
// The two words that func_00138B10 copies after it made the pools.
extern unsigned int D_0029C4DC;
extern unsigned int D_0029C4E0;
extern unsigned int D_0030463C;
extern unsigned int D_00304640;

// The two words between the root heap and the stack.
struct StackGuard {
    unsigned int unk0;              // 0x0
    unsigned int magic;             // 0x4
};

// Addresses the linker sets: the end of the program, a size of 0 for the C
// library's heap (a guess from _start) and the stack.
extern char D_0035C1A8[];
extern char D_00000000[];
extern StackGuard D_01FF8000[];

// The bounds of the root heap.
extern unsigned int D_0030471C;
extern unsigned int D_00304720;
extern FileBootArgs *D_00304724;
// The arguments of main.
extern int D_0032F3F8;
extern char **D_0032F3FC;

extern "C" {
int func_001389D8(void);
void func_00138B10(void);
void func_00138CB0(void);
}

#endif
