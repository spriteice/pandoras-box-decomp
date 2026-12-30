#include "game/wadEntry.h"
#include "game/listPool.h"
#include "game/stdDynaStringDB.h"
#include "game/wadContext.h"

static inline bool RecordStackEmpty() {
    return D_00333834 >= WAD_RECORD_STACK_CAPACITY;
}

static inline void AppendToCurrentRecord(ItemHeader *header) {
    if (RecordStackEmpty()) {
        return;
    }
    ItemRecord *parent = static_cast<ItemRecord *>(D_00333838[D_00333834]);
    if (!parent->headers) {
        parent->headers = new ItemHeaderList;
    }
    static_cast<ItemHeaderList *>(parent->headers)->Add(header);
}

// The first lookup can find a header outside the current database.
// Only replace an entry when both lookups succeed.
static inline void RegisterHeader(const char *name, ItemHeader *found, ItemHeader *header) {
    if (!name[0] || name[0] == ' ') {
        return;
    }
    if ((header->tag & (SERVER_RECORD_FLAG << 16))
        && (header->tag & 0xFFFF) != CONTEXT_SERVER_TYPE) {
        return;
    }
    if (!found || !func_00175958()->func_00175A70(name)) {
        func_00175958()->func_00175B38(name, header);
    } else {
        func_00175958()->func_00175B08(name, header);
    }
}

// Type 30. An empty entry refers to a header by name. Otherwise the payload
// selects the server that makes the header.
void func_001789E0(WadEntry *entry, const void *payload) {
    const char *name = entry->name;
    ItemHeader *found = static_cast<ItemHeader *>(func_0017A658(name));
    ItemHeader *header;
    if (!entry->size) {
        if (!found) {
            return;
        }
        header = found;
        AppendToCurrentRecord(header);
    } else {
        const ItemHeader *data = static_cast<const ItemHeader *>(payload);
        header = ServerOf(data->tag & 0xFFFF)->Slot10(entry, data);
        if (header) {
            RegisterHeader(name, found, header);
            AppendToCurrentRecord(header);
        }
    }

    // A null result from Slot10 still reaches the pending push.
    if (D_00333830) {
        D_00333830 = 0;
        D_00333838[--D_00333834] = header;
    }
}

// Type 40. Request a push of the next record.
void func_00178BE8(WadEntry *, const void *) {
    D_00333830 = 1;
}

// Type 50. Tell the server that the current record is complete, then pop it.
void func_00178BF8(WadEntry *entry, const void *) {
    ItemHeader *header = D_00333838[D_00333834];
    ServerOf(header->tag & 0xFFFF)->Slot11(entry, header);
    D_00333834++;
}

// Types 70 and 666. Create an item by name and push it on its own server.
void func_00178C70(WadEntry *entry, const void *) {
    ItemHeader *header = static_cast<ItemHeader *>(func_00175958()->func_00175A90(entry->name));
    ServerItem *item = ServerOf(header->tag & 0xFFFF)->Slot5(header);
    ServerOf(item->type)->Slot16(item);
}

// Types 80 and 777. The first payload byte selects the server to pop.
void func_00178CF8(WadEntry *, const void *payload) {
    ServerOf(*static_cast<const signed char *>(payload))->Slot17();
}
