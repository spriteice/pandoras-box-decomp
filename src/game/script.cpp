#include "game/script.h"
#include "game/unknown.h"

// Destroy the mirror when its item goes away.
extern "C" inline void func_0025B678(ServerItem4 *item) {
    delete item->unk4C;
    item->unk4C = 0;
}

// Hand the item to the mirror.
extern "C" inline void func_0025B6B0(ServerItem4 *item) {
    item->unk4C->func_00129990(item);
}

// Create the mirror of a "SCR_Mirror" item on first use, from the description
// in the item's data, and set the item's callbacks. The padded target after the
// first block shows the assert. func_00129990 ignores the item it gets.
extern "C" inline void func_00245858(ServerItem4 *item) {
    if (!item->unk4C) {
        GAME_ASSERT();
        const MirrorData *data = reinterpret_cast<const MirrorData *>(item->unk50 + item->unk58);
        item->unk4C = new ScriptMirror(item, data);
    }
    item->unk30 = func_0025B678;
    if (item->flags & 4) {
        if (!item->owner || (item->owner->flags & 1) == 0) {
            item->unk2C = func_0025B6B0;
            if (item->unk2A >= 0) {
                item->unk4C->func_00129990(item);
            }
        }
    }
}

const ScriptType D_002B14E0 = { func_00245858 };

// Register the scripts by name.
extern "C" void func_00131A58(void) {
    func_00175B38(func_00175958(), "SCR_Mirror", (void *)D_002B14E0.create);
    func_00175B38(func_00175958(), "SCR_cloth", (void *)func_001061F8);
}

// The callback the script server stores when it finds no other.
extern "C" void func_00131AB0(ServerItem4 *item) {
}
