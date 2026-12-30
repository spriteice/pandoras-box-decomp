#include "game/setting.h"
#include "game/file.h"
#include "game/libc.h"
#include "game/stdDynaString.h"
#include "game/wadContext.h"

// The heap for the settings and the shared pools.
const unsigned int SETTING_HEAP_SIZE = 0xB9800;
const unsigned int SETTING_HEAP_ENTRIES = 64;
const unsigned int SETTING_HASH_TEXT_SIZE = 64;

void func_0017D948(Class_002C0458 *setting, const char *path) {
    func_0017E708(path, setting);
}

void func_0017D970(const void *source, void *target, int shift, unsigned int count, int offset) {
    unsigned int mask = 0;
    unsigned int value;
    memcpy(&value, source, sizeof(value));
    while (count--) {
        mask = mask << 1 | 1;
    }
    value = (value + offset) << shift;
    mask <<= shift;

    unsigned int word;
    unsigned char *bytes = static_cast<unsigned char *>(target);
    reinterpret_cast<SettingBytes &>(word).bytes[0] = bytes[0];
    reinterpret_cast<SettingBytes &>(word).bytes[1] = bytes[1];
    reinterpret_cast<SettingBytes &>(word).bytes[2] = bytes[2];
    reinterpret_cast<SettingBytes &>(word).bytes[3] = bytes[3];
    word = (mask & value) | (word & ~mask);
    bytes[0] = reinterpret_cast<SettingBytes &>(word).bytes[0];
    bytes[1] = reinterpret_cast<SettingBytes &>(word).bytes[1];
    bytes[2] = reinterpret_cast<SettingBytes &>(word).bytes[2];
    bytes[3] = reinterpret_cast<SettingBytes &>(word).bytes[3];
}

int func_0017DA78(const void *source, int shift, unsigned int count, int offset) {
    unsigned int mask = 0;
    unsigned int value;
    memcpy(&value, source, sizeof(value));
    while (count--) {
        mask = mask << 1 | 1;
    }
    mask <<= shift;
    value = (value & mask) >> shift;
    return value - offset;
}

void Class_002C0308::Slot4() {
}

Class_002C0308 *func_0017DB30(const char *path, const char *name, float *value) {
    Class_002BACF0 *setting = new Class_002BACF0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DBD0(const char *path, unsigned int hash, float *value) {
    Class_002BACF0 *setting = new Class_002BACF0(hash, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DC70(const char *path, const char *name, unsigned short *value) {
    Class_002C01A0 *setting = new Class_002C01A0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DD10(const char *path, const char *name, unsigned int *value) {
    Class_002BAD68 *setting = new Class_002BAD68(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DDB0(const char *path, const char *name, int *value) {
    Class_002BADE0 *setting = new Class_002BADE0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DE50(const char *path, const char *name, unsigned short *value) {
    Class_002C0290 *setting = new Class_002C0290(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DEF0(const char *path, const char *name, short *value) {
    Class_002BAE58 *setting = new Class_002BAE58(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DF90(const char *path, const char *name, unsigned char *value) {
    Class_002BAF48 *setting = new Class_002BAF48(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0128::Class_002C0128(unsigned int hash, unsigned int *address, unsigned int mask)
    : Class_002C0308(hash), value(address), mask(mask) {
    format.word = SETTING_INT;
}

const char *settingBoolNames[3] = {"FALSE", "TRUE", 0};

Class_002C0308 *func_0017E0A8(const char *path, const char *name, int *value) {
    return func_0017E478(path, name, reinterpret_cast<short *>(value), settingBoolNames, 0);
}

Class_002C0308 *func_0017E0D8(const char *path, const char *name, char *value, int size) {
    Class_002C00B0 *setting = new Class_002C00B0(name, value, size, false);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017E170(const char *path, const char *name, unsigned int *value, int size) {
    Class_002C00B0 *setting =
        new Class_002C00B0(name, reinterpret_cast<char *>(value), size, true);
    func_0017D948(setting, path);
    return setting;
}

Class_002C00B0::Class_002C00B0(const char *name, char *address, int size, bool hash)
    : Class_002C0308(name), value(address) {
    length = size;
    hashed = hash;
    format.word = SETTING_STRING;
}

Class_002C00B0::Class_002C00B0(unsigned int nameHash, char *address, int size, bool hash)
    : Class_002C0308(nameHash), value(address) {
    length = size;
    hashed = hash;
    format.word = SETTING_STRING;
}

// A hash setting always reads text, even on a saving stream. The length comes
// from the setting and is not clamped to the local buffer.
inline void ReadSettingHash(Class_002C03A8 *stream, unsigned int *address, unsigned int size) {
    char text[SETTING_HASH_TEXT_SIZE];
    for (unsigned int i = 0; i < size; i++) {
        unsigned char character;
        stream->Transfer(&character, sizeof(character));
        text[i] = character;
        if (!character) {
            break;
        }
    }
    text[size - 1] = 0;
    *address = func_00175780(text, 0);
}

inline void TransferSettingText(Class_002C03A8 *stream, char *text, unsigned int size) {
    if (stream->saving) {
        unsigned int bytes = strlen(text) + 1;
        stream->Transfer(text, bytes);
    } else {
        for (unsigned int i = 0; i < size; i++) {
            unsigned char character;
            stream->Transfer(&character, sizeof(character));
            text[i] = character;
            if (!character) {
                break;
            }
        }
        text[size - 1] = 0;
    }
}

void Class_002C00B0::Transfer(Class_002C03A8 *stream, int) {
    if (hashed) {
        ReadSettingHash(stream, reinterpret_cast<unsigned int *>(value), length);
    } else {
        TransferSettingText(stream, value, length);
    }
}

Class_002C0308 *func_0017E478(const char *path, const char *name, short *value,
                              const char **names, int last) {
    Class_002BAC78 *setting = new Class_002BAC78(name, value, names, last);
    func_0017D948(setting, path);
    return setting;
}

void func_0017E528(const char *) {
}

// Make the heap for the settings and the shared pools, then the root of all groups.
void func_0017E530(void) {
    Heap *heap = func_0013E090();
    void *memory = func_0013DC78(D_0032F198, SETTING_HEAP_SIZE, ALLOCATION_ALIGNMENT);
    D_0032EC4C = func_0013D710(memory, SETTING_HEAP_SIZE, "VFS", SETTING_HEAP_ENTRIES);
    func_0013E0C0(heap);
    func_0013E158(D_0032EC4C);
    func_0017ECA8();
    func_0017F1C8();
    D_0029C74C = 0;
    D_0029C740 = new Class_002C03D0(0, 0, SETTING_KIND_GROUP);
    D_0029C744 = new (D_0032EC4C, ALLOCATION_ALIGNMENT) SettingCursor;
    func_0013E180();
    func_00180D08(D_0029C744, D_0029C740);
    func_00180CD8(D_0029C744, D_0029C740);
    func_00181068();
    func_0017E690("/");
}

void func_0017E690(const char *path) {
    func_00180DF0(D_0029C744, path);
}

void func_0017E6B8(const char *path) {
    func_00180BC8(D_0029C744, path);
}

Class_002C03D0 *func_0017E6E0(const char *path) {
    return func_00180C50(D_0029C744, path);
}

void func_0017E708(const char *path, Class_002C0458 *setting) {
    Class_002C03D0 *previous = D_0029C744->group;
    func_00180DF0(D_0029C744, path);
    func_0017F448(D_0029C744->group, setting);
    func_00180D08(D_0029C744, previous);
}

void func_0017E770(void) {
}

Class_002C0458 *func_0017E778(const char *path) {
    return func_00181020(D_0029C744, path);
}

// The second copy of the path is never read. One pointer scans the name and then holds
// the data (docs/compiler-survey.md#source-shapes-found-so-far).
int func_0017E7A0(const char *name, const char *path, int minVersion, int) {
    int result = -1;
    Class_002C03D0 *previous = D_0029C744->group;
    char tag[32];
    func_0028A2B0(tag, "TWK_%s", name);
    char *p = tag;
    while (*p && *p != '.') {
        p++;
    }
    *p = 0;
    p = static_cast<char *>(func_0017A658(tag));
    if (p) {
        SettingBlock *block = reinterpret_cast<SettingBlock *>(p);
        func_001865A8(func_0017A7A8(tag), tag);
        Class_002BD8A8 file(block->data, block->size);
        char copy[FILE_PATH_CAPACITY];
        char directory[FILE_PATH_CAPACITY];
        strcpy(directory, path);
        if (directory[strlen(directory) - 1] != '/') {
            strcat(directory, "/");
        }
        strcpy(copy, directory);
        SettingCursor cursor;
        func_00180D08(&cursor, D_0029C740);
        func_00180CD8(&cursor, D_0029C740);
        func_00180DF0(&cursor, directory);
        result = func_00180090(&file, &cursor, tag, minVersion);
        file.Close();
        __builtin_delete(p);
    }
    func_00180D08(D_0029C744, previous);
    return result;
}
