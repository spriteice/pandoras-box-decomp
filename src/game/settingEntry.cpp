#include "game/Class_002C0380.h"
#include "game/libc.h"
#include "game/serverContext.h"
#include "game/setting.h"
#include "game/stdDynaStringDB.h"

// Type 0x72. The instance number comes from the path.
void func_0017EAD0(WadEntry *entry, const void *payload) {
    entry->MarkIfAllocated();
    const SettingInstancePayload *data = static_cast<const SettingInstancePayload *>(payload);
    unsigned int size = sizeof(data->unk0) + strlen(data->path) + 1;
    func_0017FF00(data->path, data->unk0, static_cast<const char *>(payload) + size,
                  entry->size - size);
}

// Type 0x71. Keep a copy for func_0017E7A0 if the load fails. Padding after
// the flag test and after the failed load shows the two asserts.
void func_0017EB40(WadEntry *entry, const void *payload) {
    GAME_ASSERT();
    entry->MarkIfAllocated();
    const SettingFileHeader *header = static_cast<const SettingFileHeader *>(payload);
    const char *start = static_cast<const char *>(payload);
    if (header->magic == SETTING_FILE_MAGIC) {
        start = reinterpret_cast<const char *>(header + 1);
    }
    if (*reinterpret_cast<const unsigned char *>(start) != SETTING_PATH_TAG) {
        return;
    }
    SettingCursor cursor;
    func_00180D08(&cursor, D_0029C740);
    func_00180CD8(&cursor, D_0029C740);
    Class_002BD8A8 file(const_cast<char *>(static_cast<const char *>(payload)), entry->size);
    D_0029C73C = 1;
    if (func_00180090(&file, &cursor, entry->name, 0) < 0) {
        char *copy = static_cast<char *>(__builtin_vec_new(entry->size + sizeof(int) + 1));
        SettingBlock *block = reinterpret_cast<SettingBlock *>(copy);
        block->size = entry->size;
        memcpy(block->data, payload, entry->size);
        copy[entry->size + sizeof(block->size)] = 0;
        func_00175958()->func_00175B38(entry->name, copy);
        GAME_ASSERT();
    }
    D_0029C73C = 0;
    file.Close();
}
