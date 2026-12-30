#include "game/serverTable.h"
#include "game/packet.h"
#include "game/stdDynaStringDB.h"
#include "game/vid.h"
#include "game/wadContext.h"
#include "game/wadEntry.h"

// Empty the table, make the root server and reset the stack of records and the pause.
extern "C" void func_0017A398(void) {
    for (unsigned int i = 0; i < SERVER_TYPE_COUNT; i++) {
        SetServerOf(i, 0);
    }
    D_0032E848[0] = new Class_002C0898(&D_002FD8E8);
    D_00333834 = WAD_RECORD_STACK_CAPACITY;
    D_00333830 = 0;
    D_0032EC50 = 0;
}

// The root only makes servers of type 5. Only the instruction order shows the assert.
ServerItem *Class_002C0898::Slot19(ItemHeader *header) {
    GAME_ASSERT();
    return new Class_002BD6E8(static_cast<ServerGroupRecord *>(header));
}

// Find data by name in the current database, then through the current wad.
extern "C" void *func_0017A588(const char *name, int *found) {
    void *data = func_00175958()->func_00175AB0(name);
    if (func_00175958()->m_notFound) {
        if (ServerOf(27) && CurrentWad()) {
            return CurrentWad()->FindData(name, found);
        }
        *found = 0;
        return 0;
    }
    *found = 1;
    return data;
}

// The same without reporting whether the name was found.
extern "C" void *func_0017A658(const char *name) {
    void *data = func_00175958()->func_00175AB0(name);
    if (func_00175958()->m_notFound) {
        if (ServerOf(27) && CurrentWad()) {
            return func_00186818(CurrentWad(), name);
        }
        return 0;
    }
    return data;
}

// The same by hash.
extern "C" void *func_0017A700(unsigned int key) {
    void *data = func_00175958()->func_00175AD8(key);
    if (func_00175958()->m_notFound) {
        if (ServerOf(27) && CurrentWad()) {
            return func_001868F0(CurrentWad(), key);
        }
        return 0;
    }
    return data;
}

extern "C" wadContext *func_0017A7A8(const char *name) {
    return func_00186678(CurrentWad(), name);
}

extern "C" void func_0017A7F0(const char *name, void *value) {
    func_00175958()->func_00175B38(name, value);
}

// Carry out a requested pause or resume, then update the server of type 5.
extern "C" void func_0017A830(void) {
    Class_002C0898 *root = static_cast<Class_002C0898 *>(D_0032E848[0]);
    if (root->pause) {
        root->Slot12();
    } else if (root->resume) {
        root->Slot13();
    }
    D_0032E848[5]->Slot3();
}

extern "C" void func_0017A8B8(void) {
    ServerOf(8)->Slot15();
    ServerOf(12)->Slot15();
}

extern "C" void func_0017A910(void) {
    func_0013F8A0();
    func_0017A398();
    func_00182FF0(&D_002FD900);
}
