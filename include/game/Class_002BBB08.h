#ifndef GAME_CLASS_002BBB08_H
#define GAME_CLASS_002BBB08_H

#include "game/serverManager.h"

// The camera server.
struct Class_002BBB08 : Class_002BFC10 {
    Pool *pool;                     // 0x48

    Class_002BBB08(const ServerRecord *record);
    virtual ~Class_002BBB08();
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *item);
};

// The manager of the camera servers.
struct Class_002BBA28 : Class_002C3040 {
    Class_002BBA28(const ServerGroupRecord *record);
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

#endif
