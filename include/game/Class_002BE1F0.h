#ifndef GAME_CLASS_002BE1F0_H
#define GAME_CLASS_002BE1F0_H

#include "game/serverManager.h"

// The emitter server. Class_002BFC10 lies between it and ServerManager.
// The sound group's current server is a Class_002BE470.
struct Class_002BE1F0 : ServerManager {
    char pad30[0x18];               // 0x30
    Pool *pool;                     // 0x48
    Class_002C0978 *soundServer;    // 0x4C

    Class_002BE1F0(const ServerRecord *record);
};

#endif
