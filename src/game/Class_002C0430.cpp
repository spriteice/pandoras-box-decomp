#include "game/setting.h"

void func_001809D0(Class_002C0430 *entry) {
    D_0029C748 = entry;
    entry->callback(entry->arg1, entry->arg2, entry->arg3);
    D_0029C748 = 0;
}
