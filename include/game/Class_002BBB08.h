#ifndef GAME_CLASS_002BBB08_H
#define GAME_CLASS_002BBB08_H

#include "game/serverManager.h"

// The camera server.
struct Class_002BBB08 : Class_002BFC10 {
    Pool *pool;                     // 0x48

    Class_002BBB08(const ServerRecord *record);
    virtual ~Class_002BBB08();
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *item);
};

// The manager of the camera servers.
struct Class_002BBA28 : Class_002C3040 {
    Class_002BBA28(const ServerGroupRecord *record) : Class_002C3040(record) {}
    virtual void Slot3();
    // Allocate a camera server from its record.
    virtual Class_002C0978 *Slot19(ItemHeader *header) {
        return new Class_002BBB08(static_cast<ItemServerRecord *>(header));
    }
    // Let the virtual destructor free the server.
    virtual void Slot21(Class_002C0978 *server) {
        delete server;
    }
};

// The cameras' group. Its default manager is a Class_002BBA28.
struct Class_002BB968 : Class_002C2F80 {
    Class_002BB968(const ServerGroupRecord *record) : Class_002C2F80(record) {
        func_00135FC0(9);
    }
    virtual ~Class_002BB968() {}
    // The same as in the base, but the original has a copy of its own.
    virtual void Slot3() { DefaultServer()->Slot3(); }
    // Use the group's own id for both halves of the new manager's tag.
    virtual Class_002C3040 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        return new Class_002BBA28(&record);
    }
};

#endif
