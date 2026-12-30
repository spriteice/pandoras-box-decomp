#ifndef GAME_WADMANAGER_H
#define GAME_WADMANAGER_H

#include "game/serverManager.h"
#include "game/wadContext.h"

struct Class_002C3B28;

// The wad manager takes the two defaults in the same order as Class_002C3040.
struct WadServerManager : ServerManager {
    Class_002C3B28 *group;          // 0x30
    unsigned int unk34;             // 0x34  from the group's unkD0
    unsigned int unk38;             // 0x38  from the group's unkCC

    WadServerManager(const ServerGroupRecord *record)
        : ServerManager(record), unk34(record->unk18), unk38(record->unk14) {
        flags &= ~0x20;
    }
};

// func_00187A08 sets the cursor when a walk begins.
struct Class_002BFE10 : WadServerManager {
    RenderLink *cursor;             // 0x3C

    Class_002BFE10(const ServerGroupRecord *record) : WadServerManager(record) {}
    virtual ~Class_002BFE10();
    virtual void Slot2();
    virtual void Slot3();
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ItemHeader *Slot14(int useDefault);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *server);
    virtual int Slot22(Class_002C0978 *server, ItemHeader *header);
    virtual int Slot23(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
    virtual int Slot25(Class_002C0978 *server);
    virtual Class_002C0978 *Slot26(ItemHeader *header);
};

// The base of the wad group Class_002BFD50, which supplies slot 22.
struct Class_002C3B28 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    // Save the defaults for the manager created by Slot2.
    Class_002C3B28(const ServerGroupRecord *record)
        : Class_002C07E0(record) {
        unkD0 = record->unk18;
        unkCC = record->unk14;
        defaultIndex = 0;
        magic.value = record->magic;
    }

    inline wadContext *TopWad();

    // Slot2 installs the manager in this slot.
    Class_002C0978 *DefaultServer() {
        return ServerAt(defaultIndex);
    }

    // Install this table before calling the group destructor.
    virtual inline ~Class_002C3B28();
    virtual inline void Slot2();
    // Update through the default manager.
    virtual void Slot3() { DefaultServer()->Slot3(); }
    // Suspend through the default manager.
    virtual void Slot12() { DefaultServer()->Slot12(); }
    // Resume through the default manager.
    virtual void Slot13() { DefaultServer()->Slot13(); }
    // Ask the current server or the default manager for a record.
    virtual ItemHeader *Slot14(int useDefault) {
        if (useDefault) {
            return DefaultServer()->Slot14(0);
        }
        return ServerAt(objects.Top()->unk1C)->Slot14(0);
    }
    // Make the server current.
    virtual void Slot16(ServerItem *object) {
        objects.Push(static_cast<Class_002C0978 *>(object));
    }
    // Restore the preceding server.
    virtual Class_002C0978 *Slot17() { return objects.Pop(); }
    // Return null when the stack is empty.
    virtual Class_002C0978 *Slot18() { return objects.Current(); }
    // Only server records go to the default manager.
    virtual unsigned int Slot19(const ItemHeader *header) {
        if (header->tag & (SERVER_RECORD_FLAG << 16)) {
            return defaultIndex;
        }
        return objects.Top()->unk1C;
    }
    virtual Class_002BFE10 *Slot22() = 0;
};

// The server of type 27.
struct Class_002BFD50 : Class_002C3B28 {
    Pool *unkD8;                    // 0xD8, 16-byte records for func_00186418
    Pool *listPool;                 // 0xDC, cleared when a wad takes it

    Class_002BFD50(const ServerGroupRecord *record) : Class_002C3B28(record) {
        unkD8 = func_0013D910(func_0013E090(), 0x10, 4, 0, ALLOCATION_ALIGNMENT);
        listPool = 0;
    }
    virtual ~Class_002BFD50() {
        func_0013DB28(unkD8);
    }
    virtual inline void Slot16(ServerItem *object);
    virtual inline Class_002C0978 *Slot17();
    // Use the group's own id for both halves of the new manager's tag.
    virtual Class_002BFE10 *Slot22() {
        ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
        return new Class_002BFE10(&record);
    }
};

inline Class_002BFE10 *WadManager() {
    return static_cast<Class_002BFE10 *>(
        static_cast<Class_002C3B28 *>(ServerOf(27))->DefaultServer());
}

// Start or advance the walk over the manager's list. Both return null at the end.
extern "C" wadContext *func_00187A08(Class_002BFE10 *manager);
extern "C" wadContext *func_00187A28(Class_002BFE10 *manager);

#endif
