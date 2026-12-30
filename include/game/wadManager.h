#ifndef GAME_WADMANAGER_H
#define GAME_WADMANAGER_H

#include "game/serverManager.h"
#include "game/wadContext.h"

// The manager of all loaded wads. Its size is 0x40.
struct Class_002BFE10 : ServerManager {
    char pad30[0xC];                // 0x30
    RenderLink *cursor;             // 0x3C  of the walk by the two functions below

    Class_002BFE10(const ServerGroupRecord *record);
};

// The group of the wads. Its fields repeat those of Class_002C2F80.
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

inline Class_002BFE10 *WadManager() {
    return static_cast<Class_002BFE10 *>(
        static_cast<Class_002C3B28 *>(ServerOf(27))->DefaultServer());
}

// Walk all loaded wads. Both return null at the end.
extern "C" wadContext *func_00187A08(Class_002BFE10 *manager);
extern "C" wadContext *func_00187A28(Class_002BFE10 *manager);

#endif
