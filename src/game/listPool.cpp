#include "game/listPool.h"
#include "game/wadManager.h"

// Make the default pool.
void func_00178D38(int count, int grow) {
    D_0029C4C0 = func_00178D60(count, grow);
}

// Make a pool of 12-byte items on the current heap.
Pool *func_00178D60(int count, int grow) {
    return func_0013D910(func_0013E090(), sizeof(WadPoolNode), count, grow, 8);
}

// Take an item from the selected pool.
void *func_00178DA8(void) {
    return func_0013DA10(D_0029C4C4);
}

// Give an item back to the selected pool.
void func_00178DD0(void *item) {
    func_0013DB18(D_0029C4C4, item);
}

static inline Pool *WadListPool(wadContext *wad) {
    return wad ? wad->ListPool() : 0;
}

// The pool for new lists: the wad group's own, the current wad's or the default.
Pool *func_00178DF8(void) {
    Class_002BFD50 *group = static_cast<Class_002BFD50 *>(ServerOf(27));
    if (group->listPool) {
        return group->listPool;
    }
    Pool *pool = WadListPool(static_cast<wadContext *>(group->Slot18()));
    if (pool) {
        return pool;
    }
    return D_0029C4C0;
}

// Select the pool for the next items.
void func_00178E50(Pool *pool) {
    D_0029C4C4 = pool;
}
