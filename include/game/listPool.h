#ifndef GAME_LISTPOOL_H
#define GAME_LISTPOOL_H

#include "game/serverContext.h"

// The default pool for lists. func_00178DF8 returns it when neither the wad
// group nor the current wad has a pool of its own.
extern Pool *D_0029C4C0;
// func_00178E50 selects the head's pool for taking and freeing nodes.
extern Pool *D_0029C4C4;

extern "C" {
void func_00178D38(int count, int grow);
Pool *func_00178D60(int count, int grow);
void *func_00178DA8(void);
void func_00178DD0(void *item);
Pool *func_00178DF8(void);
void func_00178E50(Pool *pool);
}

// All three callers keep the allocated head across this implicit constructor
// and ignore its result. The written constructor below sets the pool.
struct ItemHeaderListBase : ServerNodeHead {};

// The head of the circular list of headers that a record can own. It keeps the
// pool that its nodes come from.
struct ItemHeaderList : ItemHeaderListBase {
    Pool *pool;                     // 0x8

    ItemHeaderList() {
        pool = func_00178DF8();
    }

    // In func_001789E0 the assert pads the join after the head is made.
    void Add(ItemHeader *header) {
        GAME_ASSERT();
        func_00178E50(pool);
        ItemHeaderNode *node = static_cast<ItemHeaderNode *>(func_00178DA8());
        node->Init(header);
        PushBack(node);
    }

    void *operator new(unsigned int) {
        return func_0013DA10(func_00178DF8());
    }
};

#endif
