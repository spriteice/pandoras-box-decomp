#include "game/contextServerManager.h"

// A record without a server and a missing record both give zero.
inline Class_002C0620 *FindContextServer(const char *name) {
    ContextServerRecord *found = static_cast<ContextServerRecord *>(func_0017A658(name));
    return found ? found->Server() : 0;
}

// Assign the server a table slot, attach it to its parent and create the
// items described by its record. A leading star selects the current parent.
inline int ContextServerManager::Slot22(Class_002C0978 *object, ItemHeader *header) {
    Class_002C0700 *server = static_cast<Class_002C0700 *>(object);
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
            static_cast<Class_002C0700 *>(group->objects.Top())->list.PushFront(server);
        } else {
            Class_002C0700 *owner = FindContextServer(parent);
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
inline int ContextServerManager::Slot23(Class_002C0978 *object) {
    Class_002C0700 *server = static_cast<Class_002C0700 *>(object);
    // Only the order in Class_002C0540::Slot23 shows the assert. The event type
    // is stored after the register saves and the first data word of the event.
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
inline int ContextServerManager::Slot24(Class_002C0978 *object) {
    Class_002C0700 *server = static_cast<Class_002C0700 *>(object);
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
inline int ContextServerManager::Slot25(Class_002C0978 *object) {
    Class_002C0700 *server = static_cast<Class_002C0700 *>(object);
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

// Attach the contexts once the group and all the child items are set up.
int Class_002C0540::Slot22(Class_002C0978 *server, ItemHeader *header) {
    ContextServerManager::Slot22(server, header);
    static_cast<Class_002C0620 *>(server)->func_00134C20();
    return 1;
}

// Notify the server after activating its items.
int Class_002C0540::Slot25(Class_002C0978 *server) {
    if (ContextServerManager::Slot25(server)) {
        ServerEvent event(0x79);
        static_cast<Class_002C0620 *>(server)->func_00134A50(&event);
        return 1;
    }
    return 0;
}

// Notify the server after the last stop.
int Class_002C0540::Slot24(Class_002C0978 *server) {
    if (ContextServerManager::Slot24(server)) {
        ServerEvent event(0x7A);
        static_cast<Class_002C0620 *>(server)->func_00134A50(&event);
        return 1;
    }
    return 0;
}

// Send the event before releasing even a shared reference.
int Class_002C0540::Slot23(Class_002C0978 *server) {
    ServerEvent event(0x7B);
    static_cast<Class_002C0620 *>(server)->func_00134A50(&event);
    return ContextServerManager::Slot23(server);
}

// Find the first server with this key in the given wad.
Class_002C0620 *Class_002C0540::func_00135CC8(wadContext *wad, unsigned int key) {
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        Class_002C0620 *server = static_cast<Class_002C0620 *>(it.Get());
        if (server->wad == wad && server->unk98 == key) {
            return server;
        }
    }
    return 0;
}
