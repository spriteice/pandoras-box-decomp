#ifndef GAME_SERVERMANAGER_H
#define GAME_SERVERMANAGER_H

#include "game/serverItem4.h"

struct Class_002BFC10;

// The file contains the parent's name. The wad entry supplies the other name.
struct ItemServerFile : ServerRecord {
    unsigned int unshared;          // 0x14
    char parentName[24];            // 0x18
};

struct ItemServerRecord : ServerRecord {
    unsigned int unshared;          // 0x14
    Class_002C0978 *server;         // 0x18
    char parentName[24];            // 0x1C
    char name[24];                  // 0x34

    Class_002C2B38 *Server() const {
        return static_cast<Class_002C2B38 *>(server);
    }

    // The manager Class_002C3040 keeps servers with this layout instead.
    Class_002BFC10 *PlainServer() const;

    // Only the order in Slot23 shows the assert. The new top of the free slots
    // is stored before the record is loaded.
    void ClearServer() {
        GAME_ASSERT();
        server = 0;
    }

    // Both kinds of record start without a list or a server.
    ItemServerRecord(unsigned int type, unsigned int id, unsigned int value8,
                     unsigned int valueC, unsigned int value10 = 0,
                     unsigned int separate = 0, const char *parent = "",
                     const char *own = "") {
        tag = ((id | SERVER_RECORD_FLAG) << 16) | type;
        headers = 0;
        unk8 = value8;
        unkC = valueC;
        magic = value10;
        unshared = separate;
        server = 0;
        func_00289910(parentName, parent);
        func_00289910(name, own);
    }
};

struct ManagerIterator {
    RenderLink *current;            // 0x0

    ManagerIterator(RenderLink *first) : current(first) {}

    bool Done() const {
        return !current;
    }

    Class_002C0978 *Get() const {
        return static_cast<Class_002C0978 *>(current);
    }

    void Advance() {
        current = current->next;
    }
};

// A server is linked through the same second base as an item in a tree.
// The manager's list ends at null.
struct ServerManager : Class_002C0978 {
    RenderLink *first;              // 0x24
    RenderLink *last;               // 0x28
    unsigned int count;             // 0x2C

    // Start with an empty list and use the record's magic.
    ServerManager(const ServerRecord *record)
        : Class_002C0978(record), first(0), last(0), count(0) {
        magic.value = record->magic;
    }

    // Inline both base destructors so the script manager installs only the
    // root table and calls the item destructor directly.
    virtual ~ServerManager() {}
    // These shared methods remain in assembly. Declaring them inline keeps
    // the compiler from looking elsewhere for slots 11 to 13 and 20.
    virtual inline void Slot4();
    virtual inline ServerItem *Slot5(ItemHeader *header);
    virtual inline int Slot6(ServerItem *item);
    virtual inline int Slot8(ServerItem *item);
    virtual inline void Slot9(ServerItem *item);
    // No default action.
    virtual void Slot11(const WadEntry *, const ItemHeader *) {}
    // Copy bit 0x20 into the skip flag, preserving an existing skip.
    virtual void Slot12() {
        for (ManagerIterator it(first); !it.Done(); it.Advance()) {
            ServerItem *item = it.Get();
            item->flags |= (item->flags >> 1) & SERVER_ITEM_SKIP_UPDATE;
        }
    }
    // Resume all the servers.
    virtual void Slot13() {
        for (ManagerIterator it(first); !it.Done(); it.Advance()) {
            it.Get()->flags &= ~SERVER_ITEM_SKIP_UPDATE;
        }
    }
    // A server, or an instance in the servers derived from Class_002BFC10.
    virtual ServerItem *Slot19(ItemHeader *header) = 0;
    // No server by default.
    virtual Class_002C0978 *Slot20() { return 0; }
    virtual void Slot21(Class_002C0978 *server) = 0;
    virtual int Slot22(Class_002C0978 *server, ItemHeader *header) = 0;
    virtual int Slot23(Class_002C0978 *server) = 0;
    virtual int Slot24(Class_002C0978 *server) = 0;
    virtual int Slot25(Class_002C0978 *server) = 0;
    virtual Class_002C0978 *Slot26(ItemHeader *header) = 0;
};

// A server of one wad for items in a plain list, like Class_002C0700 for
// instances. Its constructor sets the same fields, and slots 22 to 26 of the manager
// Class_002C3040 use them the same way. The slots declared without a body
// stay in assembly. The parameters of slots 21 to 25 have ServerManager's type,
// although these servers hold other items.
struct Class_002BFC10 : ServerManager {
    unsigned int references;        // 0x30
    unsigned int starts;            // 0x34
    ItemServerRecord *record;       // 0x38
    ServerItemListBase list;        // 0x3C  child servers
    wadContext *wad;                // 0x44

    Class_002BFC10(const ServerRecord *record) : ServerManager(record) {
        id = record->tag;
        unk6 = 0xFFFF;
        references = 1;
        starts = 0;
    }

    // See ServerManager's destructor.
    virtual ~Class_002BFC10() {}
    // No additional setup.
    virtual void Slot2() {}
    virtual inline void Slot3();
    virtual inline ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data);
    virtual inline ServerItem *Slot19(ItemHeader *header);
    virtual inline void Slot21(Class_002C0978 *item);
    virtual inline int Slot22(Class_002C0978 *item, ItemHeader *header);
    virtual int Slot23(Class_002C0978 *item) { return 1; }
    virtual inline int Slot24(Class_002C0978 *item);
    virtual inline int Slot25(Class_002C0978 *item);
    // Slot5 tries this before creating a new item.
    virtual Class_002C0978 *Slot26(ItemHeader *header) { return 0; }
};

inline Class_002BFC10 *ItemServerRecord::PlainServer() const {
    return static_cast<Class_002BFC10 *>(server);
}

// The base of the child servers of types 15, 19, 28 and 39. Their shared
// constructor sets unk48.
struct Class_002BF880 : Class_002BFC10 {
    unsigned int unk48;             // 0x48

    Class_002BF880(const ServerRecord *record);
};

// A group keeps the table of servers for this item type.
struct ItemServerManager : ServerManager {
    Class_002C2A78 *group;          // 0x30
    unsigned int unk34;             // 0x34
    unsigned int unk38;             // 0x38

    ItemServerManager(const ServerRecord *record);
    // See ServerManager's destructor.
    virtual ~ItemServerManager() {}
    // No additional setup.
    virtual void Slot2() {}
    // Make the record from the file and mark it as a server.
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data) {
        // Only the order shows the assert. The argument saves precede the allocation size.
        GAME_ASSERT();
        const ItemServerFile *file = static_cast<const ItemServerFile *>(data);
        return new ItemServerRecord(file->tag & 0xFFFF, (file->tag >> 16) & 0xFFF,
                                    file->unk8, file->unkC, file->magic, file->unshared,
                                    file->parentName, entry->name);
    }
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
            record->Server()->references++;
            return record->server;
        }
        return 0;
    }
};

// The manager of servers with the layout of Class_002BFC10, in a Class_002C2F80
// group. The code of slots 2, 10, 14 and 22 to 26 repeats ItemServerManager's with that
// layout, probably from one template over the server's type. The tools refuse templates.
struct Class_002C3040 : ServerManager {
    Class_002C2F80 *group;          // 0x30
    unsigned int unk34;             // 0x34
    unsigned int unk38;             // 0x38

    // The two defaults reverse order between the record and the manager.
    Class_002C3040(const ServerGroupRecord *record)
        : ServerManager(record), unk34(record->unk18), unk38(record->unk14) {
        flags &= ~0x20;
    }
    // See ServerManager's destructor.
    virtual ~Class_002C3040() {}
    // No additional setup.
    virtual void Slot2() {}
    virtual inline void Slot3();
    // Make the record from the file and mark it as a server.
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data) {
        // Only the order shows the assert. The argument saves precede the allocation size.
        GAME_ASSERT();
        const ItemServerFile *file = static_cast<const ItemServerFile *>(data);
        return new ItemServerRecord(file->tag & 0xFFFF, (file->tag >> 16) & 0xFFF,
                                    file->unk8, file->unkC, file->magic, file->unshared,
                                    file->parentName, entry->name);
    }
    // Supply the manager's defaults for an unnamed server.
    virtual ItemHeader *Slot14(int) {
        return new ItemServerRecord(id, id, unk38, unk34);
    }
    virtual inline ServerItem *Slot19(ItemHeader *header);
    virtual inline void Slot21(Class_002C0978 *server);
    virtual inline int Slot22(Class_002C0978 *server, ItemHeader *header);
    virtual inline int Slot23(Class_002C0978 *server);
    virtual inline int Slot24(Class_002C0978 *server);
    virtual inline int Slot25(Class_002C0978 *server);
    // Slot5 tries to share a server before allocating one.
    virtual Class_002C0978 *Slot26(ItemHeader *header) {
        ItemServerRecord *record = static_cast<ItemServerRecord *>(header);
        if (record->server && !record->unshared) {
            record->PlainServer()->references++;
            return record->server;
        }
        return 0;
    }
};

// Manager of the script servers, one per loaded wad.
struct Class_002BD9D0 : ItemServerManager {
    Class_002BD9D0(const ServerRecord *record);
    virtual void Slot3();
    // Allocate a script server from its record.
    virtual Class_002C0978 *Slot19(ItemHeader *header) {
        return new Class_002BDAB0(static_cast<ItemServerRecord *>(header));
    }
    // Let the virtual destructor free the server.
    virtual void Slot21(Class_002C0978 *server) {
        delete server;
    }
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);
};

#endif
