#include "game/primContext.h"

// Assign the next context list to these servers.
Class_002BD1D8::Class_002BD1D8(const ServerGroupRecord *record) : Class_002C2E68(record) {
    func_00135FC0(PRIM_SERVER_TYPE);
}

// Stop each instance that has one of the two low flags, unless it is suspended.
void renEEPrimContext::Slot27() {
    ManagerIterator it(first);
    while (!it.Done()) {
        ServerItem *item = static_cast<ServerItem *>(it.current);
        it.Advance();
        if (!(item->flags & SERVER_ITEM_SKIP_UPDATE) && (item->flags & 3)) {
            Slot8(item);
        }
    }
}
