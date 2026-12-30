#ifndef GAME_LIGHTSERVER_H
#define GAME_LIGHTSERVER_H

#include "game/primInstance.h"
#include "game/serverManager.h"
#include "game/sphereList.h"

// The manager of the servers of type 6. func_00152110 finds the lights through it.
struct Class_002BBCA8 : Class_002C3040 {
    SphereList *spheres;            // 0x3C
    unsigned int unk40;             // 0x40
    char pad44[0x34];               // 0x44

    Class_002BBCA8(const ServerGroupRecord *record);
    virtual ~Class_002BBCA8();
    virtual void Slot3();
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);
};

// The lights' group, type 6.
struct Class_002BBBE8 : Class_002C2F80 {
    Class_002BBBE8(const ServerGroupRecord *record) : Class_002C2F80(record) {}
    virtual ~Class_002BBBE8() {}
    virtual Class_002C3040 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        D_0029C084 = new Class_002BBCA8(&record);
        return D_0029C084;
    }
};

#endif
