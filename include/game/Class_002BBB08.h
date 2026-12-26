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

#endif
