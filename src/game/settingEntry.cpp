#include "game/Class_002C0380.h"
#include "game/libc.h"
#include "game/serverContext.h"
#include "game/setting.h"
#include "game/stdDynaStringDB.h"

// Type 0x72. Settings for an instance, which the path names by number.
void func_0017EAD0(WadEntry *entry, const void *payload) {
    entry->MarkIfAllocated();
    const SettingTextPayload *data = static_cast<const SettingTextPayload *>(payload);
    unsigned int size = strlen(data->path) + 5;
    func_0017FF00(data->path, data->unk0, static_cast<const char *>(payload) + size,
                  entry->size - size);
}

// Type 0x71. If a group does not exist yet, keep a copy in the database for
// func_0017E7A0. The copy ends with a zero byte. The two padded labels show the asserts.
void func_0017EB40(WadEntry *entry, const void *payload) {
    entry->MarkIfAllocated();
    GAME_ASSERT();
    const SettingFileHeader *header = static_cast<const SettingFileHeader *>(payload);
    const char *start = static_cast<const char *>(payload);
    if (header->magic == SETTING_FILE_MAGIC) {
        start = reinterpret_cast<const char *>(header + 1);
    }
    if (*reinterpret_cast<const unsigned char *>(start) != 0x80) {
        return;
    }
    SettingCursor cursor;
    func_00180D08(&cursor, D_0029C740);
    func_00180CD8(&cursor, D_0029C740);
    Class_002BD8A8 file(const_cast<char *>(static_cast<const char *>(payload)), entry->size);
    D_0029C73C = 1;
    if (func_00180090(&file, &cursor, entry->name, 0) < 0) {
        SettingBlock *copy = static_cast<SettingBlock *>(__builtin_vec_new(entry->size + 5));
        copy->size = entry->size;
        memcpy(copy->data, payload, entry->size);
        copy->data[entry->size] = 0;
        func_00175958()->func_00175B38(entry->name, copy);
        GAME_ASSERT();
    }
    D_0029C73C = 0;
    file.Close();
}
