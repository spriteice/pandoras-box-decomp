#include "game/listPool.h"
#include "game/serverContext.h"
#include "game/wadManager.h"

// Make the default pool.
void func_00178D38(int count, int grow) {
    D_0029C4C0 = func_00178D60(count, grow);
}

// The circular list head and its nodes share a pool. The head holds the
// pool pointer where a node holds the item header.
Pool *func_00178D60(int count, int grow) {
    return func_0013D910(func_0013E090(), sizeof(ItemHeaderNode), count, grow,
                         ALLOCATION_ALIGNMENT);
}

// Take an item from the selected pool.
void *func_00178DA8(void) {
    return func_0013DA10(D_0029C4C4);
}

// Give an item back to the selected pool.
void func_00178DD0(void *item) {
    func_0013DB18(D_0029C4C4, item);
}

static inline Pool *CurrentWadListPool() {
    wadContext *wad = CurrentWad();
    return wad ? wad->ListPool() : 0;
}

// Look up the pool for both allocation and release of a list head.
Pool *func_00178DF8(void) {
    Class_002BFD50 *group = static_cast<Class_002BFD50 *>(ServerOf(27));
    if (group->listPool) {
        return group->listPool;
    }
    Pool *pool = CurrentWadListPool();
    if (pool) {
        return pool;
    }
    return D_0029C4C0;
}

// Select the pool for the next items.
void func_00178E50(Pool *pool) {
    D_0029C4C4 = pool;
}
