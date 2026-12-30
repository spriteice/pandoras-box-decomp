#ifndef GAME_WADCONTEXT_H
#define GAME_WADCONTEXT_H

#include "game/contextPool.h"
#include "game/stdDynaStringDB.h"

const unsigned int WAD_POOL_LIST_COUNT = 64;

struct WadPoolNode : RenderLink {
    Pool *pool;                     // 0x8
};

// func_00186418 allocates this 20-byte object with the wad's database.
// func_0017ED88 drains two lists with heads at offsets 0 and 8.
struct WadLists;

// The wad counts active items and keeps a separate list of child servers.
struct Class_002BFFD0 : CountingServer {
    unsigned int references;        // 0x2C
    unsigned int starts;            // 0x30
    ItemServerRecord *record;       // 0x34
    ServerItemListBase children;    // 0x38

    Class_002BFFD0(const ServerRecord *record);
    virtual ~Class_002BFFD0();
    virtual void Slot2();
    virtual void Slot3();
    virtual int Slot22(ServerItem *item, ItemHeader *header);
};

// Class_002BFEF0.
struct wadContext : Class_002BFFD0 {
    wadContext *parent;             // 0x40  current wad when the manager adds this one
    void *unk44;                    // 0x44
    WadLists *lists;                // 0x48
    stdDynaStringDB *m_db;          // 0x4C
    wadContext *m_children[6];      // 0x50
    char pad68[0xC];                // 0x68
    Heap *unk74;                    // 0x74
    Pool *m_listPool;               // 0x78, may be null
    ServerNodeHead m_callbacks;     // 0x7C, called by func_00186BA8
    ServerNodeHead *m_pools[WAD_POOL_LIST_COUNT]; // 0x84
    wadContext *m_next;             // 0x184
    ContextMap m_contexts;          // 0x188
    char pad19C[8];                 // 0x19C

    wadContext(const ServerRecord *record);
    virtual ~wadContext();
    void *FindData(const char *name, int *found);

    Pool *ListPool() const {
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

// Slot16 also copies the pushed pointer to D_0029C74C. Slot17 leaves that
// copy alone when there is no current wad.
struct WadListStack {
    WadLists *entries[16];          // 0x0
    int top;                        // 0x40

    // Only the order in Slot16 shows the assert. The top is read before
    // the address of the separate copy is formed.
    void Push(WadLists *lists) {
        GAME_ASSERT();
        entries[++top] = lists;
    }

    void Pop() {
        top--;
    }
};

extern WadListStack D_002FDDC8;
extern WadLists *D_0029C74C;

inline wadContext *CurrentWad() {
    return static_cast<wadContext *>(ServerOf(27)->Slot18());
}

extern "C" {
// These three look in the current database, then in the current wad, its children and
// the global database. They return null for a missing name. The first also reports
// whether the name was found, since a stored value can be null.
void *func_0017A588(const char *name, int *found);
void *func_0017A658(const char *name);
void *func_0017A700(unsigned int key);
// The wad that holds the name, from the current one down. Needs a current wad.
wadContext *func_0017A7A8(const char *name);
// Add an entry to the current database.
void func_0017A7F0(const char *name, void *value);
// The wad in this tree whose own database holds the name, or null.
wadContext *func_00186678(wadContext *wad, const char *name);
// Search the tree of wads by name or hash, then the global database.
void *func_00186818(wadContext *wad, const char *name);
void *func_001868F0(wadContext *wad, unsigned int hash);
Pool *func_00187868(wadContext *wad, unsigned int index, unsigned int itemSize,
                    int count, int grow, unsigned int alignment);
}

#endif
