#ifndef GAME_SERVERFACTORY_H
#define GAME_SERVERFACTORY_H

#include "game/serverManager.h"

// The manager of the servers of type 7.
struct Class_002BBF28 : Class_002C3040 {
    Class_002BBF28(const ServerGroupRecord *record) : Class_002C3040(record) {}
    virtual ~Class_002BBF28();
    virtual void Slot3();
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *server);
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

// The group of type 3.
struct Class_002BFA70 : Class_002C2F80 {
    char padD8[0x404];              // 0xD8

    Class_002BFA70(const ServerGroupRecord *record) : Class_002C2F80(record) {
        func_00135FC0(3);
    }
    virtual ~Class_002BFA70();
    virtual void Slot3();
    virtual Class_002C3040 *Slot22();
};

// The insertion search starts at the last link inserted. Removing that
// link moves the cursor to a neighbour, or back to the head.
struct OrderedServerList : ServerNodeHead {
    RenderLink *cursor;             // 0x8

    OrderedServerList() : cursor(this) {}
};

// Items are linked in descending order of magic.
struct OrderedServer : Class_002C0978 {
    OrderedServerList list;         // 0x24
    unsigned int count;             // 0x30

    OrderedServer(const ServerRecord *record) : Class_002C0978(record), count(0) {
        magic.value = record->magic;
    }
};

// The server of type 5 makes all the others. Types 2 and 13 call its destructor.
struct Class_002BD6E8 : OrderedServer {
    Class_002BD6E8(const ServerGroupRecord *record) : OrderedServer(record) {}
    virtual ~Class_002BD6E8();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual void Slot7(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
    virtual Class_002C0978 *Slot19(const ServerGroupRecord *record);
    virtual Class_002C0978 *Slot20();
    virtual void Slot21(Class_002C0978 *server);
    virtual int Slot22(Class_002C0978 *server, ItemHeader *header);
    virtual int Slot23(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);
    virtual Class_002C0978 *Slot26(ItemHeader *header);
};

// The server of type 10.
struct Class_002BB348 : CountingServer {
    Class_002BFD10 *packet;         // 0x2C  allocated by Slot2

    Class_002BB348(const ServerGroupRecord *record) : CountingServer(record) {}
    virtual ~Class_002BB348();
    virtual void Slot2();
    virtual void Slot3();
};

// The server of type 11.
struct Class_002BD7C8 : CountingServer {
    Class_002BD7C8(const ServerGroupRecord *record) : CountingServer(record) {
        D_0029C7CC = 1;
    }
    virtual ~Class_002BD7C8();
    virtual void Slot3();
};

extern Pool *D_00334F44;
extern Pool *D_00334F48;

// The server of type 16.
struct Class_002BB268 : ServerManager {
    unsigned int nextId;            // 0x30  Slot10 assigns it when Type() is zero

    Class_002BB268(const ServerGroupRecord *record) : ServerManager(record), nextId(0) {
        // The original reads the capacity before it asks for the heap.
        unsigned int capacity = unk18;
        D_00334F44 = func_0013D910(func_0013E090(), 0xA4, capacity, 0, ALLOCATION_ALIGNMENT);
        D_00334F48 = func_0013D910(func_0013E090(), 0x14, 0x20, 0, ALLOCATION_ALIGNMENT);
        func_00135FC0(16);
    }
    virtual ~Class_002BB268();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot7(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *item);
    virtual int Slot22(Class_002C0978 *item, ItemHeader *header);
    virtual int Slot23(Class_002C0978 *item);
    virtual int Slot24(Class_002C0978 *item);
    virtual int Slot25(Class_002C0978 *item);
    virtual Class_002C0978 *Slot26(ItemHeader *header);
};

// The two other factories share all but the destructor, update and creation.
struct Class_002BC9E8 : Class_002BD6E8 {
    char pad34[0x140];              // 0x34

    Class_002BC9E8(const ServerGroupRecord *record);
    virtual ~Class_002BC9E8();
    virtual void Slot3();
    virtual Class_002C0978 *Slot19(const ServerGroupRecord *record);
};

struct Class_002BD608 : Class_002BD6E8 {
    char pad34[0x18];               // 0x34

    Class_002BD608(const ServerGroupRecord *record);
    virtual ~Class_002BD608();
    virtual void Slot3();
    virtual Class_002C0978 *Slot19(const ServerGroupRecord *record);
};

// The server of type 21.
struct Class_002BE860 : CountingServer {
    char pad2C[0x460C];             // 0x2C

    Class_002BE860(const ServerGroupRecord *record);
    virtual ~Class_002BE860();
    virtual void Slot3();
    virtual void Slot12();
    virtual void Slot13();
};

// The server of type 32. Slot19 returns zero. Its parameters are unknown.
struct Class_002BCB68 : Class_002C0978 {
    char pad24[0x348];              // 0x24

    Class_002BCB68(const ServerGroupRecord *record);
    virtual ~Class_002BCB68();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual void Slot7(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual void Slot11(WadEntry *entry, const ItemHeader *data);
    virtual void Slot12();
    virtual void Slot13();
    virtual int Slot19();
};

// The remaining groups have out-of-line constructors.
struct Class_002BC1C8 : Class_002C2F80 {
    Class_002BC1C8(const ServerGroupRecord *record);
    virtual ~Class_002BC1C8();
    virtual void Slot3();
    virtual void Slot15();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BCF58 : Class_002C2F80 {
    Class_002BCF58(const ServerGroupRecord *record);
    virtual ~Class_002BCF58();
    virtual void Slot3();
    virtual void Slot15();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BDDD0 : Class_002C2F80 {
    Class_002BDDD0(const ServerGroupRecord *record);
    virtual ~Class_002BDDD0();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BAFE8 : Class_002C2F80 {
    Class_002BAFE8(const ServerGroupRecord *record);
    virtual ~Class_002BAFE8();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BE550 : Class_002C2F80 {
    Class_002BE550(const ServerGroupRecord *record);
    virtual ~Class_002BE550();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BF500 : Class_002C2E68 {
    Class_002BF500(const ServerGroupRecord *record);
    virtual ~Class_002BF500();
    virtual Class_002C3040 *Slot22();
};

struct Class_002BC638;

// The base of the group of type 30 has its own set of stack methods.
struct Class_002C28D8 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    Class_002C28D8(const ServerGroupRecord *record);
    virtual ~Class_002C28D8();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot12();
    virtual void Slot13();
    virtual ItemHeader *Slot14(int useDefault);
    virtual void Slot16(ServerItem *object);
    virtual Class_002C0978 *Slot17();
    virtual Class_002C0978 *Slot18();
    virtual unsigned int Slot19(const ItemHeader *header);
    virtual Class_002BC638 *Slot22() = 0;
};

struct Class_002BC578 : Class_002C28D8 {
    Class_002BC578(const ServerGroupRecord *record);
    virtual ~Class_002BC578();
    virtual void Slot3();
    virtual Class_002BC638 *Slot22();
};

#endif
