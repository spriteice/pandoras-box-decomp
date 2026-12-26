#ifndef GAME_CLASS_002BE1F0_H
#define GAME_CLASS_002BE1F0_H

#include "game/serverManager.h"

struct SoundListener;

// The emitter server. The sound group's current server is a Class_002BE470.
struct Class_002BE1F0 : Class_002BFC10 {
    Pool *pool;                     // 0x48
    Class_002C0978 *soundServer;    // 0x4C

    Class_002BE1F0(const ServerRecord *record);
    virtual ~Class_002BE1F0();
    virtual void Slot3();
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *item);
    virtual int Slot22(Class_002C0978 *item, ItemHeader *header);
    virtual int Slot24(Class_002C0978 *item);
    virtual int Slot25(Class_002C0978 *item);
    // Give every emitter that has a type the listener.
    void func_00172230(SoundListener *listener);
    void func_00172298();
    void func_001722E0();
};

// The list in Slot22 has its own out-of-line constructor for the empty head.
struct EmitterServerList : ServerItemList {
    // Return the nodes to the pool before destroying the manager.
    ~EmitterServerList() {
        Clear();
    }
};

// The manager of the emitter servers. It keeps a list of its own, in the order the
// servers were made. func_00172458 passes each of them to func_00172230.
struct Class_002BE110 : Class_002C3040 {
    EmitterServerList list;         // 0x3C

    // Use the group defaults and start with an empty list of servers.
    Class_002BE110(const ServerGroupRecord *record) : Class_002C3040(record) {}
    virtual Class_002C0978 *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);
    // Give every emitter that has a type the listener.
    void func_00172458(SoundListener *listener);
};

// The emitters' group. Its default manager is a Class_002BE110.
struct Class_002BE050 : Class_002C2F80 {
    Class_002BE050(const ServerGroupRecord *record);
    virtual ~Class_002BE050();
    virtual void Slot3();
    virtual void Slot12();
    virtual void Slot13();
    virtual Class_002C3040 *Slot22();
    // Make a listener that follows the instance, or stays in place if it is null.
    SoundListener *func_00172A60(PlacedInstance *instance);
};

#endif
