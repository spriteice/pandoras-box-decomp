#ifndef GAME_WADCONTEXT_H
#define GAME_WADCONTEXT_H

#include "game/stdDynaStringDB.h"

struct wadContext {
    char pad0[0x4C];
    stdDynaStringDB *m_db;           // 0x4C
    wadContext *m_children[6];       // 0x50
    void *FindData(const char *name, int *found);
};

#endif
