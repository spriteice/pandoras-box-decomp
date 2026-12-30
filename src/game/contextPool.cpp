#include "game/contextPool.h"
#include "game/soundEmitter.h"
#include "game/wadContext.h"

// Set up the empty map.
void ContextMap::func_00131AC8() {
    func_00231E30(5);
}

// Hand every unused context back to its server, then destroy the entries. The
// contexts in use are not in the lists.
void ContextMap::func_00131AE8() {
    ContextMapIterator it(this);
    while (!it.Done()) {
        ContextEntry *entry = it.Get();
        while (entry->free > 0) {
            ServerContext *context = entry->Front();
            entry->PopFront();
            context->func_00130E60();
            ServerOf(context->type)->Slot9(context);
        }
        delete entry;
        it.Advance();
    }
    func_00230B18();
}

// Tag the item with a value of its server's current object. The original loads
// a whole word, so the value passes through a variable.
inline void SetCurrent(ServerItem *item, unsigned int type) {
    unsigned int id = ServerOf(type)->Slot18()->unk1C;
    item->unk6 = id;
}

// Take an unused context of the header, or create one within its limit. A used
// one starts again from its header. The padded targets at the end show the last
// two asserts.
ServerContext *ContextMap::func_00131C18(ServerHeader *header, int flag) {
    ContextEntry *entry = Find(header);
    if (!entry) {
        entry = new ContextEntry;
        Insert(header, entry);
    }
    ServerContext *result;
    if (entry->free > 0) {
        result = entry->Front();
        entry->PopFront();
        ServerContext *context = result;
        if (flag) {
            SetCurrent(context, 1);
        }
        for (unsigned int i = 0; i < SERVER_LIST_COUNT; i++) {
            for (ServerIterator it(context->lists[i]); !it.Done(); it.Advance()) {
                LinkedItem *item = it.Get();
                if (item->type == 3) {
                    func_00100B78(static_cast<ServerItem3 *>(item), 0, 0);
                }
                if (item->type == 15) {
                    ServerItem15 *item15 = static_cast<ServerItem15 *>(static_cast<HeaderItem *>(item));
                    int count = item15->entries->count;
                    for (int j = 0; j < count; j++) {
                        ItemEntry *e = item15->entries->entries[j];
                        ServerItem3 *model = e->item;
                        if (model && !(func_00100AB8(model) & 1)) {
                            e->unk30 = e->unk34;
                            func_001004B8(model);
                        }
                    }
                }
                if (flag) {
                    SetCurrent(item, item->type);
                }
            }
        }
        context->func_001309C0(0);
        ServerOf(context->type)->Slot6(context);
    } else if (entry->total < entry->limit) {
        ServerContext *created =
            static_cast<ServerContext *>(ServerOf(header->tag & 0xFFFF)->Slot5(header));
        ServerOf(created->type)->Slot6(created);
        entry->total++;
        result = created;
    } else {
        result = 0;
        GAME_ASSERT();
    }
    GAME_ASSERT();
    return result;
}

// Increase the limit and put the newly created contexts on the unused list.
void ContextMap::func_00131F40(ServerHeader *header, int count) {
    ContextEntry *entry = Find(header);
    if (!entry) {
        entry = new ContextEntry;
        Insert(header, entry);
    }
    entry->limit += count;
    for (int i = 0; i < count; i++) {
        ServerContext *context =
            static_cast<ServerContext *>(ServerOf(header->tag & 0xFFFF)->Slot5(header));
        context->unkF8 |= 2;
        context->func_00130E60();
        entry->contexts.PushFront(context);
        entry->total++;
        entry->free++;
    }
}

// Return a context to the pool. Advance before detaching each direct child,
// preserving its world matrix across the change of owner.
void ContextMap::func_00132088(ServerContext *context) {
    if (context->owner) {
        context->owner->func_00131570(context);
    }
    if (context->flags & SERVER_ITEM_ACTIVE) {
        ServerOf(context->type)->Slot8(context);
    }
    context->func_00130E60();

    LinkedItem *first = context->First(15);
    if (first) {
        func_00156B00(first);
    }
    func_0011F870(D_0032E848[21], context);
    for (ServerIterator it(context->List(19)); !it.Done(); it.Advance()) {
        LinkedItem *item = it.Get();
        if (item->id == 0) {
            func_0015BAB8(item);
        }
    }
    for (ServerIterator it(context->List(EMITTER_SERVER_TYPE)); !it.Done(); it.Advance()) {
        static_cast<SoundEmitter *>(it.Get())->Reset();
    }

    ServerTreeIterator tree(context);
    while (tree.More()) {
        ListInstance *instance = tree.Get();
        tree.SkipChildren();
        tree.Advance();
        if (instance->owner) {
            Matrix world = instance->World();
            context->func_00131570(instance);
            instance->matrix = world;
            instance->UpdateSerial();
            // The end of the owner test is padded.
            GAME_ASSERT();
        }
    }

    ContextEntry *entry = Find(static_cast<ServerHeader *>(context->header));
    for (unsigned int i = 0; i < SERVER_LIST_COUNT; i++) {
        for (ServerIterator it(context->lists[i]); !it.Done(); it.Advance()) {
            LinkedItem *item = it.Get();
            if (item->type == 3) {
                func_00100B78(static_cast<ServerItem3 *>(item), 0, 0);
            }
        }
    }
    entry->PushFront(context);
}

// Follow only the first child at each level to find the entry for a name.
extern "C" ContextEntry *func_00132480(const char *name) {
    ServerHeader *header = static_cast<ServerHeader *>(func_0017A658(name));
    if (header) {
        for (wadContext *wad = CurrentWad(); wad; wad = wad->m_children[0]) {
            ContextEntry *entry = wad->m_contexts.Find(header);
            if (entry) {
                return entry;
            }
        }
    }
    return 0;
}

// Count the unused contexts for a name.
extern "C" int func_00132508(const char *name) {
    ContextEntry *entry = func_00132480(name);
    if (entry) {
        return entry->free;
    }
    return 0;
}

// The first entry found decides availability. A header missing from the whole
// chain gets a new entry in the current wad.
extern "C" ServerContext *func_00132530(ServerHeader *header) {
    for (wadContext *wad = CurrentWad(); wad; wad = wad->m_children[0]) {
        ContextEntry *entry = wad->m_contexts.Find(header);
        if (entry) {
            if (entry->free > 0 || entry->total < entry->limit) {
                return wad->m_contexts.func_00131C18(header, CurrentWad() == wad);
            }
            return 0;
        }
    }
    return CurrentWad()->m_contexts.func_00131C18(header, 1);
}

// Take a context by name. The padded end of the if shows the assert.
extern "C" ServerContext *func_00132648(const char *name) {
    ServerContext *result = 0;
    ServerHeader *header = static_cast<ServerHeader *>(func_0017A658(name));
    if (header) {
        result = func_00132530(header);
        GAME_ASSERT();
    }
    return result;
}

// Check availability in the first pool that has the header.
extern "C" bool func_00132688(ServerHeader *header) {
    for (wadContext *wad = CurrentWad(); wad; wad = wad->m_children[0]) {
        ContextEntry *entry = wad->m_contexts.Find(header);
        if (entry) {
            if (entry->free > 0 || entry->total < entry->limit) {
                return true;
            }
            return false;
        }
    }
    return false;
}

// Check availability by name.
extern "C" bool func_00132728(const char *name) {
    bool result = false;
    ServerHeader *header = static_cast<ServerHeader *>(func_0017A658(name));
    if (header) {
        result = func_00132688(header);
    }
    return result;
}

// Return a context to the wad selected by its server.
extern "C" void func_00132768(ServerContext *context) {
    ContextServerOf(context)->wad->m_contexts.func_00132088(context);
}

// Add unused contexts to the current wad by name.
extern "C" void func_001327B8(const char *name, int count) {
    ServerHeader *header = static_cast<ServerHeader *>(func_0017A658(name));
    if (header) {
        CurrentWad()->m_contexts.func_00131F40(header, count);
    }
}

// Add unused contexts by database key.
extern "C" void func_00132820(unsigned int key, int count) {
    ServerHeader *header = static_cast<ServerHeader *>(func_0017A700(key));
    if (header) {
        CurrentWad()->m_contexts.func_00131F40(header, count);
    }
}
