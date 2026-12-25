#ifndef GAME_WADCONTEXT_H
#define GAME_WADCONTEXT_H

#include "game/contextPool.h"
#include "game/stdDynaStringDB.h"

// Class_002BFEF0. A class between the two, Class_002BFFD0, owns the first
// fields. Where it ends is unknown.
struct wadContext : ServerBase {
    char pad24[0x28];               // 0x24
    stdDynaStringDB *m_db;          // 0x4C
    wadContext *m_children[6];      // 0x50
    char pad68[0x120];              // 0x68
    ContextMap m_contexts;          // 0x188
    char pad19C[8];                 // 0x19C

    wadContext(const ServerRecord *record);
    void *FindData(const char *name, int *found);
};

inline wadContext *CurrentWad() {
    return static_cast<wadContext *>(ServerOf(27)->Slot18());
}

extern "C" ServerHeader *func_0017A658(const char *name);
extern "C" ServerHeader *func_0017A700(unsigned int key);

#endif
