#include "game/serverManager.h"

// Only the last stop deactivates the items. Advance before calling their servers.
inline int ItemServerManager::Slot24(Class_002C0978 *object) {
    Class_002C2B38 *server = static_cast<Class_002C2B38 *>(object);
    if (--server->starts == 0) {
        ServerNodeIterator it(&server->list.head);
        while (!it.Done()) {
            ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
            it.Advance();
            if (item->flags & 4) {
                ServerOf(item->type)->Slot8(item);
            }
        }
        return 1;
    }
    if (server->flags & 2) {
        server->references--;
    }
    return 0;
}

// Count every start but activate the items only once.
inline int ItemServerManager::Slot25(Class_002C0978 *object) {
    Class_002C2B38 *server = static_cast<Class_002C2B38 *>(object);
    server->starts++;
    if (server->flags & 4) {
        return 0;
    }
    ServerNodeIterator it(&server->list.head);
    while (!it.Done()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        it.Advance();
        ServerOf(item->type)->Slot6(item);
    }
    return 1;
}

// Notify scripts after activating the server's items.
int Class_002BD9D0::Slot25(Class_002C0978 *server) {
    if (ItemServerManager::Slot25(server)) {
        func_00133450(static_cast<Class_002BDAB0 *>(server));
        return 1;
    }
    return 0;
}

// Notify scripts after the last stop.
int Class_002BD9D0::Slot24(Class_002C0978 *server) {
    if (ItemServerManager::Slot24(server)) {
        func_001335F8(static_cast<Class_002BDAB0 *>(server));
        return 1;
    }
    return 0;
}
