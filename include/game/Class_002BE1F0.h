#ifndef GAME_CLASS_002BE1F0_H
#define GAME_CLASS_002BE1F0_H

#include "game/serverManager.h"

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
};

#endif
