#ifndef GAME_STDDYNASTRINGDB_H
#define GAME_STDDYNASTRINGDB_H

#include "game/stdTree.h"

struct stdDynaStringDB {
    int m_notFound;                 // 0x0
    stdTree m_tree;                 // 0x4
    unsigned int GetDynaStringNode(const char *name);
};

extern "C" void *func_00175AB0(stdDynaStringDB *db, const char *name);
// Look up a precomputed key. Sound references use func_00175780(name, 0).
extern "C" void *func_00175AD8(stdDynaStringDB *db, unsigned int hash);
extern "C" stdDynaStringDB *func_00175948(void);
extern "C" stdDynaStringDB *func_00175958(void);
extern "C" unsigned int func_00175B38(stdDynaStringDB *db, const char *name, void *value);
extern "C" unsigned int func_00175BA0(stdDynaStringDB *db, unsigned int key, void *value);
// Remove a name.
extern "C" void func_00175C08(stdDynaStringDB *db, const char *name);
extern "C" void func_00175C78(stdDynaStringDB *db, unsigned int key);

#endif
