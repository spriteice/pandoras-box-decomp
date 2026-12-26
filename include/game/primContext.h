#ifndef GAME_PRIMCONTEXT_H
#define GAME_PRIMCONTEXT_H

#include "game/primInstance.h"
#include "game/serverManager.h"

// func_0017D0A0 makes the group of this type from a record named "renEEPrimSvr".
const unsigned int PRIM_SERVER_TYPE = 0x1C;

// Server of instances that build their own vertex packets (game/primInstance.h).
// The class name is second-hand, from the reported demo symbol for Slot3
// (config/symbol_addrs.txt).
struct renEEPrimContext : Class_002BF880 {
    renEEPrimContext(const ServerRecord *record) : Class_002BF880(record) {}
    virtual ~renEEPrimContext() {}
    virtual void Slot3();
    // Allocate an instance from its header.
    virtual ServerItem *Slot19(ItemHeader *header) {
        return new PrimInstance(static_cast<PrimHeader *>(header));
    }
    // The list holds instances, although the slot has the servers' type.
    virtual void Slot21(Class_002C0978 *item) {
        delete static_cast<PrimInstance *>(static_cast<ServerItem *>(item));
    }
    virtual void Slot27();
};

// The manager of those servers.
struct Class_002C2998 : Class_002BF7A0 {
    // Use the group defaults.
    Class_002C2998(const ServerGroupRecord *record) : Class_002BF7A0(record) {}
    virtual ~Class_002C2998() {}
    // Allocate a server from its record.
    virtual ServerItem *Slot19(ItemHeader *header) {
        return new renEEPrimContext(static_cast<ItemServerRecord *>(header));
    }
    // Let the virtual destructor free the server.
    virtual void Slot21(Class_002C0978 *server) {
        delete server;
    }
};

// The group.
struct Class_002BD1D8 : Class_002C2E68 {
    Class_002BD1D8(const ServerGroupRecord *record);
    virtual ~Class_002BD1D8() {}
    // Use the group's own id for both halves of the new manager's tag.
    virtual Class_002C3040 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        return new Class_002C2998(&record);
    }
};

#endif
