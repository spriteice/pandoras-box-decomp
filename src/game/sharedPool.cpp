#include "game/sharedPool.h"
#include "game/setting.h"

Pool *func_0017E958(void) {
    return func_0017E9B8(sizeof(Class_002C03D0));
}

Pool *func_0017E978(void) {
    return func_0017E9B8(0x34);
}

Pool *func_0017E998(void) {
    return func_0017E9B8(0x20);
}

// Find the smallest item size that fits. The first use of a pool makes all twelve.
Pool *func_0017E9B8(unsigned int size) {
    int index = -1;
    for (int i = 0; i < SHARED_POOL_COUNT; i++) {
        if (size <= D_002B2CB0[i]) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        return 0;
    }
    if (!D_0029C750[index]) {
        for (int i = SHARED_POOL_COUNT - 1; i >= 0; i--) {
            D_0029C750[i] = func_0013D910(D_0032EC4C, D_002B2CB0[i], D_002B2CE0[i], 0, 16);
        }
    }
    return D_0029C750[index];
}
