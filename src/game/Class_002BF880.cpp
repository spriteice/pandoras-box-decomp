#include "game/serverManager.h"

// Every such server starts with the shared default flags.
Class_002BF880::Class_002BF880(const ServerRecord *record) : Class_002BFC10(record) {
    unk48 = D_0029C080;
    unk4C = 2;
}

// Stop each server that has one of the two low flags. Call slot 27 of the others
// that have items.
extern "C" void func_00151150(ServerManager *manager) {
    ManagerIterator it(manager->first);
    while (!it.Done()) {
        Class_002BF880 *server = static_cast<Class_002BF880 *>(it.Get());
        it.Advance();
        // The padded end of the loop body shows the assert after advancing.
        GAME_ASSERT();
        if (server->flags & 3) {
            manager->Slot8(server);
        } else if (server->count) {
            server->Slot27();
        }
    }
}

// Call slot 28 of each server that has items.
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
