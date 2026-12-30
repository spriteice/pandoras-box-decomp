#include "game/serverFactory.h"
#include "game/Class_002BBB08.h"
#include "game/Class_002BE1F0.h"
#include "game/contextServerManager.h"
#include "game/lightServer.h"
#include "game/soundBank.h"
#include "game/wadManager.h"

// Only the order in Slot16 shows the assert. The wad supplies the pointer
// before the address of the stack is formed.
static inline void PushWadLists(WadLists *lists) {
    GAME_ASSERT();
    D_002FDDC8.Push(lists);
}

// Make the heap, database and lists current before the wad itself.
// Then push each child with a different id.
inline void Class_002BFD50::Slot16(ServerItem *object) {
    wadContext *wad = static_cast<wadContext *>(object);
    func_0013E158(wad->unk74);
    func_001759D0(wad->m_db);
    PushWadLists(wad->lists);
    D_0029C74C = wad->lists;
    Class_002C3B28::Slot16(wad);
    for (ServerNodeIterator it(&wad->children.head); !it.Done(); it.Advance()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        if (item->id != wad->id) {
            ServerOf(item->type)->Slot16(item);
        }
    }
}

// The original selects by id on pop, although it selects by type on push.
inline Class_002C0978 *Class_002BFD50::Slot17() {
    wadContext *wad = static_cast<wadContext *>(Class_002C3B28::Slot17());
    for (ServerNodeIterator it(&wad->children.head); !it.Done(); it.Advance()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        unsigned int childId = item->id;
        if (childId != wad->id) {
            ServerOf(childId)->Slot17();
        }
    }
    D_002FDDC8.Pop();
    if (CurrentWad()) {
        wadContext *top = TopWad();
        D_0029C74C = top->lists;
    }
    func_001759F8();
    func_0013E180();
    return wad;
}

// The caller has already checked for a current wad.
inline wadContext *Class_002C3B28::TopWad() {
    return static_cast<wadContext *>(objects.Top());
}

// Register the group, then look up the new manager by its assigned slot.
inline void Class_002C2A78::Slot2() {
    Class_002C07E0::Slot2();
    unsigned int slot = Add(Slot22());
    defaultIndex = slot;
    ItemServerManager *manager = static_cast<ItemServerManager *>(DefaultServer());
    manager->group = this;
    manager->unk6 = slot;
    manager->Slot2();
}

// Register the group, then look up the new manager by its assigned slot.
inline void Class_002C3B28::Slot2() {
    Class_002C07E0::Slot2();
    unsigned int slot = Add(Slot22());
    defaultIndex = slot;
    Class_002BFE10 *manager = static_cast<Class_002BFE10 *>(DefaultServer());
    manager->group = this;
    manager->unk6 = slot;
    manager->Slot2();
}

// Make the server that a record describes, using the type in its tag.
Class_002C0978 *Class_002BD6E8::Slot19(const ServerGroupRecord *record) {
    switch (record->Type()) {
    case 1:
        return new Class_002C0480(record);
    case 3:
        return new Class_002BFA70(record);
    case 4:
        return new Class_002BD910(record);
    case 6:
        return new Class_002BBBE8(record);
    case 9:
        return new Class_002BB968(record);
    case 7:
        return new Class_002BBE68(record);
    case 8:
        return new Class_002BC1C8(record);
    case 5:
        return new Class_002BD6E8(record);
    case 11:
        return new Class_002BD7C8(record);
    case 10:
        return new Class_002BB348(record);
    case 12:
        return new Class_002BCF58(record);
    case 13:
        return new Class_002BD608(record);
    case 16:
        return new Class_002BB268(record);
    case 17:
        return new Class_002BDDD0(record);
    case 20:
        return new Class_002BAFE8(record);
    case 21:
        return new Class_002BE860(record);
    case 23:
        return new Class_002BE550(record);
    case 24:
        return new Class_002BE2D0(record);
    case 26:
        return new Class_002BE050(record);
    case 27:
        return new Class_002BFD50(record);
    case 30:
        return new Class_002BC578(record);
    case 32:
        return new Class_002BCB68(record);
    case 33:
        return new Class_002BF500(record);
    case 2:
        return new Class_002BC9E8(record);
    default:
        // The padded common exit shows the assert for an unknown type.
        GAME_ASSERT();
        return 0;
    }
}
