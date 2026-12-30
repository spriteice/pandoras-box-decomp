#include "game/wadEntry.h"
#include "game/listPool.h"
#include "game/stdDynaStringDB.h"
#include "game/wadContext.h"

// Find or create the header that an entry describes, register its name and
// append it to the current record's list.
void func_001789E0(WadEntry *entry, const ItemHeader *data) {
    ItemHeader *header = static_cast<ItemHeader *>(func_0017A658(entry->name));
    if (!entry->size) {
        if (!header) {
            return;
        }
    } else {
        header = ServerOf(data->tag & 0xFFFF)->Slot10(entry, data);
        if (entry->name[0] && entry->name[0] != ' '
            && !(header->tag & (SERVER_RECORD_FLAG << 16))) {
            stdDynaStringDB *db = func_00175958();
            if (db->func_00175A70(entry->name)) {
                db->func_00175B08(entry->name, header);
            } else {
                db->func_00175B38(entry->name, header);
            }
        }
    }

    if (D_00333834 < WAD_RECORD_STACK_CAPACITY) {
        ItemRecord *parent = static_cast<ItemRecord *>(D_00333838[D_00333834]);
        ItemHeaderList *list = static_cast<ItemHeaderList *>(parent->headers);
        if (!list) {
            list = new ItemHeaderList;
            parent->headers = list;
        }
        GAME_ASSERT();
        func_00178E50(list->pool);
        ItemHeaderNode *node = static_cast<ItemHeaderNode *>(func_00178DA8());
        node->Init(header);
        list->PushBack(node);
    }

    if (D_00333830) {
        D_00333830 = 0;
        D_00333838[--D_00333834] = header;
    }
}

// Make the next header the current record.
void func_00178BE8(WadEntry *, const ItemHeader *) {
    D_00333830 = 1;
}

// Tell the server that the current record is complete and return to its parent.
void func_00178BF8(WadEntry *entry, const ItemHeader *) {
    ItemHeader *header = D_00333838[D_00333834];
    ServerOf(header->tag & 0xFFFF)->Slot11(entry, header);
    D_00333834++;
}

// Create the item of a registered header and make it current on its server.
void func_00178C70(WadEntry *entry, const ItemHeader *) {
    ItemHeader *header = static_cast<ItemHeader *>(func_00175958()->func_00175A90(entry->name));
    ServerItem *item = ServerOf(header->tag & 0xFFFF)->Slot5(header);
    ServerOf(item->type)->Slot16(item);
}

// Pop the server whose type is the payload's first byte.
void func_00178CF8(WadEntry *, const ItemHeader *data) {
    ServerOf(*reinterpret_cast<const signed char *>(data))->Slot17();
}
