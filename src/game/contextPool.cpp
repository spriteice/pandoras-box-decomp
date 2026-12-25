#include "game/contextPool.h"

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
        ServerContext *created = ServerOf(header->tag & 0xFFFF)->Slot5(header);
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
