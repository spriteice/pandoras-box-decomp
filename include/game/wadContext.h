#ifndef GAME_WADCONTEXT_H
#define GAME_WADCONTEXT_H

#include "game/contextPool.h"
#include "game/stdDynaStringDB.h"

const unsigned int WAD_POOL_LIST_COUNT = 64;

struct WadPoolNode : RenderLink {
    Pool *pool;                     // 0x8
};

// Class_002BFEF0. A class between the two, Class_002BFFD0, owns the first
// fields. Where it ends is unknown.
struct wadContext : Class_002C0978 {
    char pad24[0x28];               // 0x24
    stdDynaStringDB *m_db;          // 0x4C
    wadContext *m_children[6];      // 0x50
    char pad68[0xC];                // 0x68
    Heap *unk74;                    // 0x74
    Pool *m_listPool;               // 0x78, may be null
    char pad7C[8];                  // 0x7C
    ServerNodeHead *m_pools[WAD_POOL_LIST_COUNT]; // 0x84
    wadContext *m_next;             // 0x184
    ContextMap m_contexts;          // 0x188
    char pad19C[8];                 // 0x19C

    wadContext(const ServerRecord *record);
    void *FindData(const char *name, int *found);

    // The padded target after the null test in func_00178DF8 shows the assert.
    Pool *ListPool() const {
        GAME_ASSERT();
        return m_listPool;
    }

    // The last wad in the chain owns the shared pools. func_00187868
    // follows the chain by calling itself. None of the loops tried match.
    ServerNodeHead *PoolList(unsigned int index) {
        if (m_next) {
            return m_next->PoolList(index);
        }
        return m_pools[index];
    }
};

inline wadContext *CurrentWad() {
    return static_cast<wadContext *>(ServerOf(27)->Slot18());
}

extern "C" void *func_0017A658(const char *name);
extern "C" void *func_0017A700(unsigned int key);
extern "C" Pool *func_00187868(wadContext *wad, unsigned int index, unsigned int itemSize,
                               int count, int grow, unsigned int alignment);

#endif
