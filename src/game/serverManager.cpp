#include "game/serverManager.h"
#include "game/wadContext.h"

// A record without a server and a missing record both give zero.
inline Class_002C2B38 *FindServer(const char *name) {
    ItemServerRecord *found = static_cast<ItemServerRecord *>(func_0017A658(name));
    return found ? found->Server() : 0;
}

// Assign the server a table slot, attach it to its parent and create the
// items described by its record. A leading star selects the current parent.
inline int ItemServerManager::Slot22(Class_002C0978 *object, ItemHeader *header) {
    Class_002C2B38 *server = static_cast<Class_002C2B38 *>(object);
    ItemServerRecord *record = static_cast<ItemServerRecord *>(header);
    server->Slot2();
    // The padded path for a reused slot shows the assert after setup.
    GAME_ASSERT();
    server->unk1C = group->Add(server);
    server->wad = CurrentWad();
    server->unk6 = unk6;
    if (!record->unshared) {
        record->server = server;
    }
    server->record = record;

    const char *parent = record->parentName;
    if (*parent && group->Slot18()) {
        if (*parent == '*') {
            static_cast<Class_002C2B38 *>(group->objects.Top())->list.PushFront(server);
        } else {
            Class_002C2B38 *owner = FindServer(parent);
            owner->list.PushFront(server);
        }
    }
    RenderLink *headers = record->headers;
    if (headers) {
        group->Slot16(server);
        for (RenderLink *link = headers->next; link != headers; link = link->next) {
            ItemHeaderNode *node = static_cast<ItemHeaderNode *>(link);
            ItemHeader *h = node->header;
            ServerItem *item = ServerOf(h->tag & 0xFFFF)->Slot5(h);
            if (!(node->header->tag & (SERVER_RECORD_FLAG << 16))) {
                ServerOf(item->type)->Slot6(item);
            } else {
                server->list.PushFront(item);
                unsigned int type = item->type;
                if (type != id) {
                    ServerOf(type)->Slot16(item);
                }
            }
        }
        group->Slot17();
    }
    return 1;
}

// The last reference releases the items and gives the index back to the group.
inline int ItemServerManager::Slot23(Class_002C0978 *object) {
    Class_002C2B38 *server = static_cast<Class_002C2B38 *>(object);
    // Only the context servers' copy of this code shows the assert.
    GAME_ASSERT();
    if (--server->references == 0) {
        server->Slot4();
        ServerItemListIterator it(&server->list.head);
        while (!it.Done()) {
            ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
            it.Advance();
            ServerOf(item->type)->Slot9(item);
        }
        server->list.Clear();
        if (group->Slot18() == server) {
            group->Slot17();
        }
        group->Remove(server->unk1C);
        server->record->ClearServer();
        return 1;
    }
    // The padded shared return shows the assert.
    GAME_ASSERT();
    return 0;
}

// Only the last stop deactivates the items. Advance before calling their servers.
inline int ItemServerManager::Slot24(Class_002C0978 *object) {
    Class_002C2B38 *server = static_cast<Class_002C2B38 *>(object);
    if (--server->starts == 0) {
        ServerItemListIterator it(&server->list.head);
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
    ServerItemListIterator it(&server->list.head);
    while (!it.Done()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        it.Advance();
        ServerOf(item->type)->Slot6(item);
    }
    return 1;
}

// A record without a server and a missing record both give zero.
inline Class_002BFC10 *FindPlainServer(const char *name) {
    ItemServerRecord *found = static_cast<ItemServerRecord *>(func_0017A658(name));
    return found ? found->PlainServer() : 0;
}

// Assign the server a table slot, attach it to its parent and create the
// items described by its record. A leading star selects the current parent.
inline int Class_002C3040::Slot22(Class_002C0978 *object, ItemHeader *header) {
    Class_002BFC10 *server = static_cast<Class_002BFC10 *>(object);
    ItemServerRecord *record = static_cast<ItemServerRecord *>(header);
    server->Slot2();
    // The padded path for a reused slot shows the assert after setup.
    GAME_ASSERT();
    server->unk1C = group->Add(server);
    server->wad = CurrentWad();
    server->unk6 = unk6;
    if (!record->unshared) {
        record->server = server;
    }
    server->record = record;

    const char *parent = record->parentName;
    if (*parent && group->Slot18()) {
        if (*parent == '*') {
            static_cast<Class_002BFC10 *>(group->objects.Top())->list.PushFront(server);
        } else {
            Class_002BFC10 *owner = FindPlainServer(parent);
            owner->list.PushFront(server);
        }
    }
    RenderLink *headers = record->headers;
    if (headers) {
        group->Slot16(server);
        for (RenderLink *link = headers->next; link != headers; link = link->next) {
            ItemHeaderNode *node = static_cast<ItemHeaderNode *>(link);
            ItemHeader *h = node->header;
            ServerItem *item = ServerOf(h->tag & 0xFFFF)->Slot5(h);
            if (!(node->header->tag & (SERVER_RECORD_FLAG << 16))) {
                ServerOf(item->type)->Slot6(item);
            } else {
                server->list.PushFront(item);
                unsigned int type = item->type;
                if (type != id) {
                    ServerOf(type)->Slot16(item);
                }
            }
        }
        group->Slot17();
    }
    return 1;
}

// The last reference releases the items and gives the index back to the group.
inline int Class_002C3040::Slot23(Class_002C0978 *object) {
    Class_002BFC10 *server = static_cast<Class_002BFC10 *>(object);
    // Only the context servers' copy of this code shows the assert.
    GAME_ASSERT();
    if (--server->references == 0) {
        server->Slot4();
        ServerItemListIterator it(&server->list.head);
        while (!it.Done()) {
            ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
            it.Advance();
            ServerOf(item->type)->Slot9(item);
        }
        server->list.Clear();
        if (group->Slot18() == server) {
            group->Slot17();
        }
        group->Remove(server->unk1C);
        server->record->ClearServer();
        return 1;
    }
    // The padded shared return shows the assert.
    GAME_ASSERT();
    return 0;
}

// Only the last stop deactivates the items. Advance before calling their servers.
inline int Class_002C3040::Slot24(Class_002C0978 *object) {
    Class_002BFC10 *server = static_cast<Class_002BFC10 *>(object);
    if (--server->starts == 0) {
        ServerItemListIterator it(&server->list.head);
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
inline int Class_002C3040::Slot25(Class_002C0978 *object) {
    Class_002BFC10 *server = static_cast<Class_002BFC10 *>(object);
    server->starts++;
    if (server->flags & 4) {
        return 0;
    }
    ServerItemListIterator it(&server->list.head);
    while (!it.Done()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        it.Advance();
        ServerOf(item->type)->Slot6(item);
    }
    return 1;
}

// Keep the current wad across consecutive updates in the same wad.
void Class_002BD9D0::Slot3() {
    PushPacketContext(D_0032ED5C);
    int pushedWad = 0;
    wadContext *current = CurrentWad();
    ManagerIterator it(first);
    while (!it.Done()) {
        Class_002BDAB0 *server = static_cast<Class_002BDAB0 *>(it.Get());
        it.Advance();
        // The padded update path and the next link read ahead of the
        // flag test show the assert after advancing.
        GAME_ASSERT();
        if (!(server->flags & SERVER_ITEM_SKIP_UPDATE)) {
            if (server->flags & 3) {
                Slot8(server);
            } else if (server->tree.count) {
                wadContext *wad = server->wad;
                int pushedItem = 0;
                if (current != wad) {
                    if (pushedWad) {
                        ServerOf(27)->Slot17();
                    }
                    current = wad;
                    ServerOf(current->type)->Slot16(current);
                    pushedWad = 1;
                }
                if (ServerOf(server->type)->Slot18() != server) {
                    ServerOf(server->type)->Slot16(server);
                    pushedItem = 1;
                }
                server->Slot3();
                if (pushedItem) {
                    ServerOf(server->type)->Slot17();
                }
            }
        }
    }
    if (pushedWad) {
        ServerOf(27)->Slot17();
    }
    PopPacketContext();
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
