#ifndef GAME_SERVERFACTORY_H
#define GAME_SERVERFACTORY_H

#include "game/Class_002BBB08.h"
#include "game/Class_002BE1F0.h"
#include "game/contextServerManager.h"
#include "game/primInstance.h"
#include "game/soundBank.h"
#include "game/wadManager.h"

// The manager of the servers of type 7.
struct Class_002BBF28 : Class_002C3040 {
    Class_002BBF28(const ServerGroupRecord *record) : Class_002C3040(record) {}
    virtual void Slot3();
};

// The group of type 7.
struct Class_002BBE68 : Class_002C2F80 {
    Class_002BBE68(const ServerGroupRecord *record) : Class_002C2F80(record) {}
    virtual ~Class_002BBE68() {}
    // Use the group's own id for both halves of the new manager's tag.
    virtual Class_002C3040 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        return new Class_002BBF28(&record);
    }
};

// The manager of the servers of type 6. func_00152110 finds the lights through it.
struct LightObject : Class_002C3040 {
    char pad3C[0x3C];               // 0x3C

    LightObject(const ServerGroupRecord *record);
};

// The lights' group, type 6.
struct Class_002BBBE8 : Class_002C2F80 {
    Class_002BBBE8(const ServerGroupRecord *record) : Class_002C2F80(record) {}
    virtual ~Class_002BBBE8() {}
    virtual Class_002C3040 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        D_0029C084 = new LightObject(&record);
        return D_0029C084;
    }
};

// The group of type 3.
struct Class_002BFA70 : Class_002C2F80 {
    char padD8[0x404];              // 0xD8

    Class_002BFA70(const ServerGroupRecord *record) : Class_002C2F80(record) {
        func_00135FC0(3);
    }
    virtual void Slot3();
    virtual Class_002C3040 *Slot22();
};

// The server of type 5 makes all the others.
struct Class_002BD6E8 : Class_002C0978 {
    ServerNodeHead list;            // 0x24
    RenderLink *cursor;             // 0x2C
    unsigned int unk30;             // 0x30

    Class_002BD6E8(const ServerGroupRecord *record) : Class_002C0978(record) {
        cursor = &list;
        unk30 = 0;
        magic.value = record->magic;
    }
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
    virtual Class_002C0978 *Slot19(const ServerGroupRecord *record);
};

// The server of type 10.
struct Class_002BB348 : Class_002C0978 {
    unsigned int unk24;             // 0x24
    unsigned int unk28;             // 0x28
    unsigned int unk2C;             // 0x2C

    Class_002BB348(const ServerGroupRecord *record) : Class_002C0978(record), unk28(0) {
        magic.value = record->magic;
    }
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

// The server of type 11.
struct Class_002BD7C8 : Class_002C0978 {
    unsigned int unk24;             // 0x24
    unsigned int unk28;             // 0x28

    Class_002BD7C8(const ServerGroupRecord *record) : Class_002C0978(record), unk28(0) {
        magic.value = record->magic;
        D_0029C7CC = 1;
    }
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

extern Pool *D_00334F44;
extern Pool *D_00334F48;

// The server of type 16.
struct Class_002BB268 : Class_002C0978 {
    unsigned int unk24;             // 0x24
    unsigned int unk28;             // 0x28
    unsigned int unk2C;             // 0x2C
    unsigned int unk30;             // 0x30

    Class_002BB268(const ServerGroupRecord *record)
        : Class_002C0978(record), unk24(0), unk28(0), unk2C(0), unk30(0) {
        magic.value = record->magic;
        D_00334F44 = func_0013D910(func_0013E090(), 0xA4, record->unk8, 0, ALLOCATION_ALIGNMENT);
        D_00334F48 = func_0013D910(func_0013E090(), 0x14, 0x20, 0, ALLOCATION_ALIGNMENT);
        func_00135FC0(16);
    }
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0015F598 : Class_002C0978 {
    char pad24[0x150];

    Server_0015F598(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_00154F78 : Class_002C0978 {
    char pad24[0xB4];

    Server_00154F78(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0014D080 : Class_002C0978 {
    char pad24[0xB4];

    Server_0014D080(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_001529C8 : Class_002C0978 {
    char pad24[0x28];

    Server_001529C8(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0011DDE8 : Class_002C0978 {
    char pad24[0xB4];

    Server_0011DDE8(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_00187F80 : Class_002C0978 {
    char pad24[0xB4];

    Server_00187F80(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0011F128 : Class_002C0978 {
    char pad24[0x4614];

    Server_0011F128(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0011CF78 : Class_002C0978 {
    char pad24[0xB4];

    Server_0011CF78(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0012BDA0 : Class_002C0978 {
    char pad24[0xB4];

    Server_0012BDA0(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0014B2D0 : Class_002C0978 {
    char pad24[0xB4];

    Server_0014B2D0(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

struct Server_0015DC20 : Class_002C0978 {
    char pad24[0x348];

    Server_0015DC20(const ServerGroupRecord *record);
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
};

#endif
