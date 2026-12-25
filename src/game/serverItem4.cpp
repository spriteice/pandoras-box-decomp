#include "game/serverItem4.h"
#include "game/wadContext.h"

// Part offsets are relative to the start of the header.
inline AttachmentPart *AttachmentHeader::Part(unsigned int index) {
    return reinterpret_cast<AttachmentPart *>(reinterpret_cast<char *>(this) + offsets[index]);
}

// The padded target at the shared flag test shows the assert.
inline int AttachmentPart::HasData() const {
    GAME_ASSERT();
    return !((flags >> 17) & 1);
}

// Data offsets are relative to the part. The order shows the assert here.
// Without it the compiler puts the indexed load in a separate block
// before the flag test and branches back to it.
inline void *AttachmentPart::Data(unsigned int index) {
    GAME_ASSERT();
    return reinterpret_cast<char *>(this) + offsets[index];
}

// Count across parts, stopping even if the chosen part has no data. The
// padded return after the search shows the assert.
inline void *AttachmentNodeBase::PartData(unsigned int index) {
    for (unsigned int i = 0; i < header->partCount; i++) {
        AttachmentPart *part = header->Part(i);
        if (index < part->count) {
            if (part->HasData()) {
                return part->Data(index);
            }
            return 0;
        }
        index -= part->count;
    }
    GAME_ASSERT();
    return 0;
}

// Each entry gives the offset of a value from the start of the script data.
inline void *ServerItem4::DataAt(unsigned int index) {
    return unk50 + reinterpret_cast<const ScriptData *>(unk50)->Offset(index);
}

// Bind the values to the node and notify the object for its first data entry.
inline void AttachmentNode::Bind(void *value, int count) {
    *unk60 = value;
    *unk64 = count;
    func_00107598(this, PartData(0), 2)->Slot3();
}

// Prepare the script, bind its data to the sub-item and optionally run it.
// The padded null-data path and loop tail show the two asserts.
ServerItem4::ServerItem4(ScriptRecord *record)
    : ItemWithList(record) {
    unk28 = record->unkA;
    magic.value = record->unk8;
    unk2A = 0;
    options = record->options;
    unk46 = record->unk20;
    unk30 = 0;
    unk34 = 0;
    unk38 = 0;
    callback = 0;
    unk4C = 0;
    if (options & SCRIPT_BYTECODE) {
        const char *code = record->entry.code;
        script = new ScriptCode(code);
    } else {
        unk2C = record->entry.create;
        script = 0;
    }
    sub = 0;
    for (unsigned int i = 0; i < SCRIPT_WORD_COUNT; i++) {
        unk60[i] = record->unkC[i];
    }
    if (record->unk24) {
        unk50 = record->unk24;
        unk54 = record->unk28;
        unk58 = record->unk2C;
        GAME_ASSERT();
    } else {
        unk54 = 0;
        unk58 = 0;
        unk50 = 0;
    }
    unk48 = !(options & 4);
    if (record->headers) {
        ItemHeaderNode *first = static_cast<ItemHeaderNode *>(record->headers->next);
        AttachmentHeader *h = static_cast<AttachmentHeader *>(first->header);
        sub = static_cast<ServerItem3 *>(ServerOf(h->tag & 0xFFFF)->Slot5(h));
        unsigned int i = 0;
        for (RenderLink *link = sub->head.next; link != &sub->head; link = link->next, i++) {
            AttachmentNode *node = static_cast<AttachmentNode *>(link);
            unsigned int n = node->unk24;
            if (!n) {
                node->Bind(&unk48);
            } else {
                unsigned int index = n - 1;
                unsigned int type = h->func_00239228(i)->type;
                // Each case has a search. Cases 5 and 3 share the final calls.
                switch (type) {
                case 5:
                    node->Bind(DataAt(index));
                    break;
                case 3:
                    node->Bind(DataAt(index));
                    break;
                case 4:
                    node->Bind(DataAt(index));
                    break;
                }
                GAME_ASSERT();
            }
        }
    }

    if (unk48 && (options & SCRIPT_RUN_ON_CREATE)) {
        owner = ContextServer()->current;
        D_0029BE04 = this;
        options |= 0x8000;
        if (options & SCRIPT_BYTECODE) {
            func_0016F1D8(script, 0, 4);
        } else if (unk2C) {
            unk2C(this);
        }
        options &= ~0x8000;
        D_0029BE04 = 0;
        owner = 0;
    }
}

// Run the destruction callback with this item current, then release the sub-item.
ServerItem4::~ServerItem4() {
    if (unk30) {
        D_0029BE04 = this;
        unk30(this);
    }
    if (sub) {
        ServerOf(sub->type)->Slot9(sub);
    }
}

// Return the wad of the script's server.
extern "C" wadContext *func_00132E38(ServerItem4 *item) {
    Class_002C07E0 *group = static_cast<Class_002C07E0 *>(ServerOf(SCRIPT_SERVER_TYPE));
    return static_cast<Class_002BDAB0 *>(group->Slot20(item))->wad;
}

// Notify the item if it has a callback.
int Class_002BDAB0::Slot25(LinkedItem *entry) {
    ServerItem4 *item = static_cast<ServerItem4 *>(entry);
    if (item->unk34) {
        item->unk34(item);
    }
    return 1;
}

// Advance before slot 8 can unlink the entry.
int Class_002BDAB0::Slot24(LinkedItem *entry) {
    ServerItem4 *item = static_cast<ServerItem4 *>(entry);
    if ((item->flags & 2) && item->nodes) {
        ServerNodeIterator it(item->nodes);
        while (!it.Done()) {
            LinkedItem *child = static_cast<LinkedItem *>(it.current);
            it.Advance();
            Class_002C07E0 *group = static_cast<Class_002C07E0 *>(ServerOf(child->type));
            if (group->Lookup(child)) {
                child->flags |= 3;
                Slot8(child);
            }
        }
    }
    if (item->sub) {
        if (item->flags & 2) {
            item->sub->flags |= 3;
        } else {
            item->sub->flags |= 1;
        }
    }
    if (item->unk38) {
        item->unk38(item);
    }
    return 1;
}

// Count down between runs. The callback can change the interval or owner.
inline void ServerItem4::Run() {
    int pushed = 0;
    if (unk2A || !unk48) {
        if (unk2A > 0) {
            unk2A--;
        }
    } else {
        D_0029BE04 = this;
        if (owner && owner->nodes) {
            pushed = 1;
            ContextServer()->func_00136260(owner);
        }
        if (options & SCRIPT_BYTECODE) {
            func_0016F1D8(script, 0, 4);
        } else if (unk2C) {
            unk2C(this);
        }
        if (unk28) {
            unk2A = unk28;
        }
        if (pushed) {
            ContextServer()->func_001362B0(owner);
        }
        D_0029BE04 = 0;
    }
}

// Advance before the current script can be unlinked or run.
void Class_002BDAB0::Slot3() {
    ItemTreeIterator it(tree);
    while (it.More()) {
        ServerItem4 *item = static_cast<ServerItem4 *>(it.Get());
        it.Advance();
        // The padded run path and the reset of skipChildren before the
        // item's flags are read show an assert after advancing.
        GAME_ASSERT();
        if (!(item->flags & SERVER_ITEM_SKIP_UPDATE)) {
            if (item->flags & 3) {
                Slot8(item);
            } else {
                item->Run();
            }
        }
    }
}

// Resolve the script by name and copy its payload. With an offset table,
// the script's private data starts after the count and all its entries.
ItemHeader *Class_002BDAB0::Slot10(const WadEntry *entry, const ItemHeader *data) {
    const ScriptFile *file = static_cast<const ScriptFile *>(data);
    ServerItemCallback create = (ServerItemCallback)func_0017A658(file->name);
    if (!create) {
        create = func_00131AB0;
    }
    if (!(file->flags & SCRIPT_OFFSET_TABLE)) {
        unsigned int size = entry->size - sizeof(ScriptFile);
        const void *payload = size ? file + 1 : 0;
        return new ScriptRecord(create, file->value, file->interval, file->flags,
                                file->arg, payload, size);
    } else {
        unsigned int size = entry->size - sizeof(ScriptFile);
        const ScriptData *payload = size ? reinterpret_cast<const ScriptData *>(file + 1) : 0;
        unsigned int tableSize;
        if (size) {
            tableSize = sizeof(payload->count) + payload->count * sizeof(unsigned int);
        } else {
            tableSize = 0;
        }
        return new ScriptRecord(create, file->value, file->interval, file->flags,
                                file->arg, payload, size, tableSize);
    }
}

// Notify each script when its server starts.
extern "C" void func_00133450(Class_002BDAB0 *server) {
    for (ItemTreeIterator it(server->tree); it.More(); it.Advance()) {
        ServerItem4 *item = static_cast<ServerItem4 *>(it.Get());
        if (item->unk34) {
            item->unk34(item);
        }
    }
}

// Notify each script when its server stops.
extern "C" void func_001335F8(Class_002BDAB0 *server) {
    for (ItemTreeIterator it(server->tree); it.More(); it.Advance()) {
        ServerItem4 *item = static_cast<ServerItem4 *>(it.Get());
        if (item->unk38) {
            item->unk38(item);
        }
    }
}

// The entries follow the table of part offsets.
inline AttachmentEntry *AttachmentHeader::func_00239228(unsigned int index) {
    return reinterpret_cast<AttachmentEntry *>(&offsets[partCount]) + index;
}

// Release only the head. LinkedItem then removes the item from its owner.
inline ItemWithList::~ItemWithList() {
    if (nodes) {
        delete nodes;
    }
}

// Reuse the first script pool or create one on the first allocation.
inline LinkedItem *Class_002BDAB0::Slot19(ItemHeader *header) {
    if (!items) {
        wadContext *first = CurrentWad();
        ServerNodeHead *list = first->PoolList(SCRIPT_SERVER_TYPE);
        if (!list) {
            items = func_00187868(first, SCRIPT_SERVER_TYPE, sizeof(ServerItem4),
                                  32, 32, POOL_ALLOCATION_ALIGNMENT);
        } else {
            ServerNodeIterator it(list);
            items = static_cast<WadPoolNode *>(it.current)->pool;
        }
    }
    return new (items) ServerItem4(static_cast<ScriptRecord *>(header));
}
