#include "game/wadBuffer.h"
#include "game/camera.h"
#include "game/serverManager.h"

const int WAD_NAME_SIZE = 24;
// The size in a WadEntry, written once the payload is complete.
const int WAD_SIZE_OFFSET = 4;
const int WAD_NAME_OFFSET = 8;
// Type 30 uses the tag at the start of the payload. With no payload
// the handler looks up the header by name.
const unsigned int HEADER_ENTRY_TYPE = 30;
const unsigned int MATERIAL_SERVER_TYPE = 8;
const unsigned int NAME_BUFFER_SIZE = 32;

// Round the payload size up to a multiple of 16 after the handler has run.
// This calculation is unsigned. SoundDriverFile compares the size as a signed int.
static inline unsigned int RoundUp(unsigned int size) {
    return (size + 15) & ~15;
}

int func_0017C628(WadEntry *entry, const void *payload) {
    WadHandler handler = func_001863B8(entry->type);
    if (handler) {
        handler(entry, payload);
    }
    return RoundUp(entry->size) + sizeof(WadEntry);
}

void func_0017C688(const char *name) {
    // The original also copies this when it gets no name, and nothing fills it.
    char empty[WAD_NAME_SIZE];
    if (!name) {
        name = empty;
    }
    char *out = D_00304714 + D_00304718;
    for (int i = 0; i < WAD_NAME_SIZE; i++) {
        out[i] = name[i];
    }
    D_00304718 += WAD_NAME_SIZE;
    D_00304710 += WAD_NAME_SIZE;
}

void func_0017C6F0(const char *name, unsigned int type, unsigned int flags) {
    D_00304718 = 0;
    AppendShort(type);
    AppendShort(flags);
    AppendInt(0);
    func_0017C688(name);
    D_00304710 = 0;
}

void func_0017C768(const char *name, unsigned int type, unsigned int flags) {
    func_0017C6F0(name, type, flags);
    func_0017C808();
}

void func_0017C790(const char *name, unsigned int type, unsigned int id, unsigned int flags) {
    func_0017C6F0(name, HEADER_ENTRY_TYPE, flags);
    AppendShort(type);
    AppendShort(id);
}

void func_0017C808(void) {
    D_00304718 = WAD_SIZE_OFFSET;
    AppendInt(D_00304710);
    func_0017C628((WadEntry *)D_00304714, D_00304714 + sizeof(WadEntry));
}

void func_0017C860(const char *name, float f1, float f2, float f3, float f4, float f5,
                   float f6, float f7, float f8, float f9, float f10, int value30, int partCount) {
    char text[NAME_BUFFER_SIZE];
    const char *prefix = "MAT_";
    strcpy(text, prefix);
    strcat(text, name);
    // Only the order shows the assert. Without it the compiler sets up
    // the destination of strcat before the source.
    GAME_ASSERT();
    func_0017C790(text, MATERIAL_SERVER_TYPE, 0, 6);
    AppendInt(0);
    AppendFloat(f1);
    AppendFloat(f2);
    AppendFloat(f3);
    AppendFloat(f9);
    AppendFloat(f5);
    AppendFloat(f6);
    AppendFloat(f7);
    AppendFloat(f8);
    AppendFloat(f4);
    AppendFloat(f10);
    AppendInt(value30);
    AppendInt(partCount);
}

void func_0017CA38(const char *name, unsigned int setHigh, unsigned int setLow,
                   unsigned int keepHigh, unsigned int keepLow, unsigned int flags,
                   float f1, float f2, float f3, float f4, float f5) {
    AppendInt(setLow);
    AppendInt(setHigh);
    AppendInt(keepLow);
    AppendInt(keepHigh);
    func_0017C688(name);
    AppendFloat(f1);
    AppendFloat(f2);
    AppendFloat(f3);
    AppendFloat(f4);
    AppendFloat(f5);
    AppendInt(flags);
}

void func_0017CBD0(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic) {
    func_0017C790(name, type, id, 0);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    func_0017C808();
}

void func_0017CCB8(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic, unsigned int value14,
                   unsigned int value18) {
    func_0017C790(name, type, id, 0);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    AppendInt(value14);
    AppendInt(value18);
    func_0017C808();
}

void func_0017CE00(const char *name, unsigned int type, unsigned int value8, unsigned int valueC,
                   unsigned int magic, unsigned int unshared, const char *parentName,
                   unsigned int flags) {
    func_0017C790(name, type, SERVER_RECORD_FLAG, flags);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    AppendInt(unshared);
    func_0017C688(parentName);
}

void func_0017CF28(WadEntry **entry, const void **payload) {
    // The original overwrites the start of the name and leaves the size at zero.
    // For the engine servers the count is 0x30, so the manager copies "0" as the name.
    D_00304718 = WAD_NAME_OFFSET;
    AppendInt(D_00304710);
    *entry = (WadEntry *)D_00304714;
    *payload = D_00304714 + sizeof(WadEntry);
}

void func_0017CF78(const char *name, unsigned int type) {
    char text[NAME_BUFFER_SIZE];
    strcpy(text, name);
    strcat(text, "_engine");
    func_0017CE00(text, type, 1024, 1024, 0, 0, D_002B1300, 0);
    WadEntry *entry;
    const void *payload;
    func_0017CF28(&entry, &payload);
    const ItemHeader *data = static_cast<const ItemHeader *>(payload);
    ItemHeader *header = ServerOf(data->tag & 0xFFFF)->Slot10(entry, data);
    ServerItem *item = ServerOf(header->tag & 0xFFFF)->Slot5(header);
    ServerOf(item->type)->Slot6(item);
    ServerOf(item->type)->Slot16(item);
}
