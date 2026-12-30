#ifndef GAME_WADMANAGER_H
#define GAME_WADMANAGER_H

#include "game/serverManager.h"
#include "game/wadContext.h"

struct Class_002C3B28;

// The wad manager takes the two defaults in the same order as Class_002C3040.
struct Class_002BFE10 : ServerManager {
    Class_002C3B28 *group;          // 0x30
    unsigned int unk34;             // 0x34  from the group's unkD0
    unsigned int unk38;             // 0x38  from the group's unkCC
    RenderLink *cursor;             // 0x3C  current server link

    Class_002BFE10(const ServerGroupRecord *record);
};

// The base of the wad group Class_002BFD50, which supplies slot 22.
struct Class_002C3B28 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    Class_002C3B28(const ServerGroupRecord *record);

    Class_002C0978 *DefaultServer() {
        return ServerAt(defaultIndex);
    }
};

// The server of type 27.
struct Class_002BFD50 : Class_002C3B28 {
    Pool *unkD8;                    // 0xD8, 16-byte records for func_00186418
    Pool *listPool;                 // 0xDC, cleared when a wad takes it

    Class_002BFD50(const ServerGroupRecord *record);
};

inline Class_002BFE10 *WadManager() {
    return static_cast<Class_002BFE10 *>(
        static_cast<Class_002C3B28 *>(ServerOf(27))->DefaultServer());
}

// Start or advance the walk over the manager's list. Both return null at the end.
extern "C" wadContext *func_00187A08(Class_002BFE10 *manager);
extern "C" wadContext *func_00187A28(Class_002BFE10 *manager);

#endif
