#ifndef GAME_SCRIPT_H
#define GAME_SCRIPT_H

#include "game/serverContext.h"

// These names are ours. The script registry calls a function by its name.
struct ScriptRegistry;

struct MirrorData {
    unsigned int unk0;              // 0x0
    unsigned int unk4;              // 0x4
};

struct ScriptMirror {
    MirrorData data;                // 0x0
    LinkedItem *item;               // 0x8
    void *unkC[2];                  // 0xC

    ScriptMirror(ServerItem4 *item, const MirrorData *data);
    ~ScriptMirror();
    void func_00129990(ServerItem4 *item);
};

// The callback that sets a script's item up. The compiler loads it from
// .rodata, which it does for a member and an array entry but not for a plain
// constant.
struct ScriptType {
    ServerItemCallback create;      // 0x0
};

extern "C" const ScriptType D_002B14E0;

extern "C" ScriptRegistry *func_00175958(void);
extern "C" unsigned int func_00175B38(ScriptRegistry *registry, const char *name, ServerItemCallback callback);
extern "C" void func_001061F8(ServerItem4 *item);

#endif
