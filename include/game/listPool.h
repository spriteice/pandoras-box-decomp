#ifndef GAME_LISTPOOL_H
#define GAME_LISTPOOL_H

#include "game/heap.h"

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

#endif
