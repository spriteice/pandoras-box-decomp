#ifndef GAME_SHAREDPOOL_H
#define GAME_SHAREDPOOL_H

#include "game/heap.h"

// Pools for small objects of any class, by item size.
const int SHARED_POOL_COUNT = 12;

extern Heap *D_0032EC4C;            // heap for the settings and the shared pools
extern const unsigned int sharedPoolItemSizes[SHARED_POOL_COUNT];
extern const unsigned short sharedPoolItemCounts[2][SHARED_POOL_COUNT];
extern Pool *D_0029C750[SHARED_POOL_COUNT];

extern "C" {
// Groups, derived groups of 0x34 bytes and callback entries of 0x20 bytes.
Pool *func_0017E958(void);
Pool *func_0017E978(void);
Pool *func_0017E998(void);
// The shared pool for items of up to the given size. Null if the size is too large.
Pool *func_0017E9B8(unsigned int size);
}

#endif
