#include "game/sharedPool.h"
#include "game/setting.h"

const unsigned int SHARED_POOL_ALIGNMENT = 16;

Pool *func_0017E958(void) {
    return func_0017E9B8(sizeof(Class_002C03D0));
}

Pool *func_0017E978(void) {
    return func_0017E9B8(sizeof(Class_002BEB60));
}

Pool *func_0017E998(void) {
    return func_0017E9B8(sizeof(Class_002C0430));
}

// Find the smallest item size that fits. The first use of a pool makes all twelve.
Pool *func_0017E9B8(unsigned int size) {
    int index = -1;
    for (int i = 0; i < SHARED_POOL_COUNT; i++) {
        if (size <= sharedPoolItemSizes[i]) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        return 0;
    }
    if (!D_0029C750[index]) {
        for (int i = SHARED_POOL_COUNT - 1; i >= 0; i--) {
            D_0029C750[i] = func_0013D910(D_0032EC4C, sharedPoolItemSizes[i],
                                          sharedPoolItemCounts[0][i], 0, SHARED_POOL_ALIGNMENT);
        }
    }
    return D_0029C750[index];
}

// One column per pool in order of increasing item size.
const unsigned int sharedPoolItemSizes[SHARED_POOL_COUNT] = {
    12, 24, 36, 128, 256, 800, 2800, 6144, 10240, 14336, 26952, 53100
};

// Only the first row is used. The next twelve counts may be a separate table.
const unsigned short sharedPoolItemCounts[2][SHARED_POOL_COUNT] = {
    {1000, 1950, 2900, 635, 80, 62, 21, 8, 9, 2, 6, 1},
    {100, 50, 50, 10, 5, 2, 1, 1, 1, 1, 1, 1}
};
