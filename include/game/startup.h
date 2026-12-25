#ifndef GAME_STARTUP_H
#define GAME_STARTUP_H

#include "game/file.h"
#include "game/heap.h"
#include "game/packet.h"

extern int D_0029BE14;
extern unsigned long D_00303628;
extern unsigned long D_00303630;

struct Timers {
    unsigned int unk0;              // 0x0
    unsigned int unk4;              // 0x4

    Timers();
};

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
        unsigned int c = items;
        for (unsigned int i = 0; i < count; i++) {
            pools[i] = CreatePool(0x10 + i * 4, c);
            c >>= 1;
        }
    }
};
extern NodePools D_002C7920;
extern NodePools D_002C7930;
extern unsigned int D_0029C4DC;
extern unsigned int D_0029C4E0;
extern unsigned int D_0030463C;
extern unsigned int D_00304640;

// Addresses the linker sets: the end of the program, a size of 0 for the C
// library's heap (a guess from _start) and the stack.
extern char D_0035C1A8[];
extern char D_00000000[];
extern char D_01FF8000[];

extern unsigned int D_0030471C;
extern unsigned int D_00304720;
extern FileBootArgs *D_00304724;
extern int D_0032F3F8;
extern char **D_0032F3FC;

extern "C" {
void func_001389D8(void);
void func_00138B10(void);
void func_00138CB0(void);
}

#endif
