#ifndef GAME_CONTEXTSERVERMANAGER_H
#define GAME_CONTEXTSERVERMANAGER_H

#include "game/contextServer.h"
#include "game/wadContext.h"

// The vtable has its own copies of ItemServerManager's slots 2, 14 and 26, so
// this is not derived from it. Both were probably instances of one template
// over the server's type. The tools refuse templates, so the code is repeated.
struct ContextServerManager : ServerManager {
    Class_002C3120 *group;          // 0x30
    unsigned int unk34;             // 0x34
    unsigned int unk38;             // 0x38

    // The two defaults reverse order between the record and the manager.
    ContextServerManager(const ServerGroupRecord *record)
        : ServerManager(record), unk34(record->unk18), unk38(record->unk14) {
        flags &= ~0x20;
    }
    // See ServerManager's destructor.
    virtual ~ContextServerManager() {}
    // No additional setup.
    virtual void Slot2() {}
    // Supply the manager's defaults for an unnamed server.
    virtual ItemHeader *Slot14(int) {
        return new ItemServerRecord(id, id, unk38, unk34);
    }
    virtual inline int Slot22(Class_002C0978 *server, ItemHeader *header);
    virtual inline int Slot23(Class_002C0978 *server);
    virtual inline int Slot24(Class_002C0978 *server);
    virtual inline int Slot25(Class_002C0978 *server);
    // Slot5 tries to share a server before allocating one.
    virtual Class_002C0978 *Slot26(ItemHeader *header) {
        ItemServerRecord *record = static_cast<ItemServerRecord *>(header);
        if (record->server && !record->unshared) {
            static_cast<Class_002C0700 *>(record->server)->references++;
            return record->server;
        }
        return 0;
    }
};

// Manager of the context servers. A wad may have several, distinguished by key.
struct Class_002C0540 : ContextServerManager {
    // Use the context manager defaults.
    Class_002C0540(const ServerGroupRecord *record) : ContextServerManager(record) {}
    // Keep the current wad across consecutive updates in the same wad.
    virtual void Slot3() {
        int pushedWad = 0;
        wadContext *current = CurrentWad();
        ManagerIterator it(first);
        while (!it.Done()) {
            Class_002C0620 *server = static_cast<Class_002C0620 *>(it.Get());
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
    }
    // Make the record from the file and the wad entry's name.
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data) {
        // Only the order shows the assert. The argument saves precede the allocation size.
        GAME_ASSERT();
        return new ContextServerRecord(static_cast<const ContextServerFile *>(data), entry->name);
    }
    // Allocate a context server from its record.
    virtual Class_002C0978 *Slot19(ItemHeader *header) {
        return new Class_002C0620(static_cast<ItemServerRecord *>(header));
    }
    // Let the virtual destructor free the server.
    virtual void Slot21(Class_002C0978 *server) {
        delete server;
    }
    virtual int Slot22(Class_002C0978 *server, ItemHeader *header);
    virtual int Slot23(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);

    Class_002C0620 *func_00135CC8(wadContext *wad, unsigned int key);
};

#endif
