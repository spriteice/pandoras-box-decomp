#include "game/contextServerManager.h"

// Register the group, then look up the new manager by its assigned slot.
inline void Class_002C3120::Slot2() {
    Class_002C07E0::Slot2();
    unsigned int slot = Add(Slot22());
    defaultIndex = slot;
    ContextServerManager *manager = static_cast<ContextServerManager *>(DefaultServer());
    manager->group = this;
    manager->unk6 = slot;
    manager->Slot2();
}

// Make the context server current before pushing children of other ids.
inline void Class_002C0480::Slot16(ServerItem *object) {
    Class_002C3120::Slot16(object);
    Class_002C0700 *server = static_cast<Class_002C0700 *>(object);
    for (ServerNodeIterator it(&server->list.head); !it.Done(); it.Advance()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        if (item->id != server->id) {
            ServerOf(item->type)->Slot16(item);
        }
    }
}

// The original selects by id on pop, although it selects by type on push.
inline Class_002C0978 *Class_002C0480::Slot17() {
    Class_002C0700 *server = static_cast<Class_002C0700 *>(Class_002C3120::Slot17());
    for (ServerNodeIterator it(&server->list.head); !it.Done(); it.Advance()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        unsigned int childId = item->id;
        if (childId != server->id) {
            ServerOf(childId)->Slot17();
        }
    }
    return server;
}

// Give the type 1 manager the group's limits.
inline ContextServerManager *Class_002C0480::Slot22() {
    ServerGroupRecord record(1, unk18, unk14, unkCC, unkD0);
    return new Class_002C0540(&record);
}

// Clear all list indices and assign the first one to contexts.
Class_002C0480::Class_002C0480(const ServerGroupRecord *record) : Class_002C3120(record) {
    // Only the order shows the assert. The magic is set before the loop index.
    GAME_ASSERT();
    for (unsigned int i = 0; i < CONTEXT_LIST_INDEX_COUNT; i++) {
        D_0032EC58[i] = ~0U;
    }
    func_00135FC0(1);
    current = 0;
}

// Use the default manager's update.
void Class_002C0480::Slot3() {
    Class_002C3120::Slot3();
}

// Assign the next context list to this server type.
extern "C" void func_00135FC0(unsigned int type) {
    D_0032EC58[type] = D_0029BE08++;
}
