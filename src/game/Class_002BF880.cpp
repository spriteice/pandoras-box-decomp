#include "game/serverManager.h"
#include "game/primInstance.h"

// Start with the shared draw mask.
Class_002BF880::Class_002BF880(const ServerRecord *record) : Class_002BFC10(record) {
    drawMask = D_0029C080;
    unk4C = 2;
}

// Test the view mask first against the server, then against each drawable.
// A stop request takes precedence over the drawable's own mask.
void Class_002BF880::Slot3() {
    unsigned int mask = D_0033104C->drawMask;
    if (mask & drawMask) {
        ManagerIterator it(first);
        while (!it.Done()) {
            DrawInstance *item = static_cast<DrawInstance *>(it.current);
            it.Advance();
            if (!(item->flags & SERVER_ITEM_SKIP_UPDATE)) {
                if (item->flags & 3) {
                    Slot8(item);
                } else if (mask & item->drawMask) {
                    Slot7(item);
                }
            }
        }
    }
}

// Before the views, request a stop for flagged servers and call slot 27 of
// the other servers with drawable instances on their lists.
extern "C" void func_00151150(ServerManager *manager) {
    ManagerIterator it(manager->first);
    while (!it.Done()) {
        Class_002BF880 *server = static_cast<Class_002BF880 *>(it.Get());
        it.Advance();
        // Only the order shows the assert. The next link is read before
        // the current link is converted to a server.
        GAME_ASSERT();
        if (server->flags & 3) {
            manager->Slot8(server);
        } else if (server->count) {
            server->Slot27();
        }
    }
}

// After the views, call slot 28 of each server with instances still on its list.
extern "C" void func_001513B8(ServerManager *manager) {
    ManagerIterator it(manager->first);
    while (!it.Done()) {
        Class_002BF880 *server = static_cast<Class_002BF880 *>(it.Get());
        it.Advance();
        if (server->count) {
            server->Slot28();
        }
    }
}
