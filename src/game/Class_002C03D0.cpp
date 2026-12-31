#include "game/Class_002BABD8.h"
#include "game/Class_002C0380.h"
#include "game/libc.h"
#include "game/setting.h"
#include "game/stdDynaString.h"

void func_0017F1C8(void) {
    D_0029C79C = func_0017E9B8(4 * sizeof(Class_002C0458 *));
    D_0029C7A0 = func_0017E9B8(8 * sizeof(Class_002C0458 *));
    D_0029C7A4 = func_0017E9B8(16 * sizeof(Class_002C0458 *));
    D_0029C7A8 = func_0017E9B8(32 * sizeof(Class_002C0458 *));
    D_0029C7AC = func_0017E9B8(64 * sizeof(Class_002C0458 *));
    D_0029C7B0 = func_0017E9B8(128 * sizeof(Class_002C0458 *));
    D_0029C7B4 = func_0017E9B8(270 * sizeof(Class_002C0458 *));
    D_0029C7B8 = func_0017E9B8(650 * sizeof(Class_002C0458 *));
}

void func_0017F260(Class_002C03D0 *group) {
    if (group->capacity == 4) {
        func_0013DB18(D_0029C79C, group->entries);
    } else if (group->capacity == 8) {
        func_0013DB18(D_0029C7A0, group->entries);
    } else if (group->capacity == 16) {
        func_0013DB18(D_0029C7A4, group->entries);
    } else if (group->capacity == 32) {
        func_0013DB18(D_0029C7A8, group->entries);
    } else if (group->capacity == 64) {
        func_0013DB18(D_0029C7AC, group->entries);
    } else if (group->capacity == 128) {
        func_0013DB18(D_0029C7B0, group->entries);
    } else if (group->capacity == 270) {
        func_0013DB18(D_0029C7B4, group->entries);
    } else if (group->capacity == 650) {
        func_0013DB18(D_0029C7B8, group->entries);
    }
}

// The padded label after the test of the parent and the instruction order show the assert.
void Class_002C03D0::Slot9(int index) {
    GAME_ASSERT();
    MarkChanged();
    memcpy(&entries[index], &entries[index + 1], (count - index - 1) * sizeof(*entries));
    count--;
}

// Only the instruction order shows this assert.
void Class_002C03D0::Slot10(int index) {
    GAME_ASSERT();
    memcpy(&entries[index], &entries[index + 1], (count - index - 1) * sizeof(*entries));
    count--;
}

// The padded label after the first allocation shows the assert.
void func_0017F448(Class_002C03D0 *group, Class_002C0458 *setting) {
    group->MarkChanged();
    group->count++;
    if (!group->entries) {
        group->capacity = 4;
        group->entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C79C));
        GAME_ASSERT();
    }
    if (group->count == 5 && group->capacity < 8) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7A0));
        group->capacity = 8;
        memcpy(entries, group->entries, 4 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C79C, group->entries);
        group->entries = entries;
    } else if (group->count == 9 && group->capacity < 16) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7A4));
        group->capacity = 16;
        memcpy(entries, group->entries, 8 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7A0, group->entries);
        group->entries = entries;
    } else if (group->count == 17 && group->capacity < 32) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7A8));
        group->capacity = 32;
        memcpy(entries, group->entries, 16 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7A4, group->entries);
        group->entries = entries;
    } else if (group->count == 33 && group->capacity < 64) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7AC));
        group->capacity = 64;
        memcpy(entries, group->entries, 32 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7A8, group->entries);
        group->entries = entries;
    } else if (group->count == 65 && group->capacity < 128) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7B0));
        group->capacity = 128;
        memcpy(entries, group->entries, 64 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7AC, group->entries);
        group->entries = entries;
    } else if (group->count == 129 && group->capacity < 270) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7B4));
        group->capacity = 270;
        memcpy(entries, group->entries, 128 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7B0, group->entries);
        group->entries = entries;
    } else if (group->count == 271 && group->capacity < 650) {
        Class_002C0458 **entries = static_cast<Class_002C0458 **>(func_0013DA10(D_0029C7B8));
        group->capacity = 650;
        memcpy(entries, group->entries, 270 * sizeof(Class_002C0458 *));
        func_0013DB18(D_0029C7B4, group->entries);
        group->entries = entries;
    }
    setting->group = group;
    group->entries[group->count - 1] = setting;
}

void Class_002C03D0::Slot4(short index) {
    if (index >= 0) {
        Class_002C0458 *entry = Slot7(index);
        Slot9(index);
        delete entry;
    }
}

short Class_002C03D0::Slot5(Class_002C0458 *entry) {
    int index = func_00180928(this, entry);
    if (index >= 0) {
        Slot9(index);
        delete entry;
    }
    return index;
}

void func_0017FB50(Class_002C03D0 *group) {
    for (int i = group->Slot8() - 1; i >= 0; i--) {
        group->Slot4(i);
    }
}

Class_002C03D0 *func_0017FBC0(Class_002C03D0 *parent, const char *name) {
    Class_002C03D0 *group = new Class_002C03D0(name, parent, SETTING_KIND_GROUP);
    func_0017F448(parent, group);
    return group;
}

Class_002C03D0 *func_0017FC68(Class_002C03D0 *parent, const char *name) {
    Class_002C03D0 *group = new Class_002C03D0(name, parent, 6);
    func_0017F448(parent, group);
    return group;
}

static inline short MaxIndex(short a, short b) {
    return a < b ? b : a;
}

static inline short MinIndex(short a, short b) {
    return a > b ? b : a;
}

Class_002C0458 *func_0017FD10(Class_002C03D0 *group, const char *name, short start, short *index) {
    if (index) {
        *index = 0;
    }
    if (strcmp("..", name) == 0) {
        return group->group;
    }
    unsigned int hash = func_00175740(name, 0);
    unsigned int groupHash = func_00175780(name, 0);
    short count = group->Slot8();
    start = MaxIndex(start, 0);
    start = MinIndex(start, count);
    for (int i = start; i < count; i++) {
        Class_002C0458 *entry = group->Slot7(i);
        unsigned int kind = entry->flags >> 1 & 0xF;
        if (kind == SETTING_KIND_GROUP || kind == 6 || kind == SETTING_KIND_INSTANCE_GROUP) {
            if (entry->nameHash == groupHash) {
                if (index) {
                    *index = i;
                }
                return entry;
            }
        } else if (entry->nameHash == hash) {
            if (index) {
                *index = i;
            }
            return entry;
        }
    }
    for (int i = 0; i < start; i++) {
        Class_002C0458 *entry = group->Slot7(i);
        unsigned int kind = entry->flags >> 1 & 0xF;
        if (kind == SETTING_KIND_GROUP || kind == 6 || kind == SETTING_KIND_INSTANCE_GROUP) {
            if (entry->nameHash == groupHash) {
                if (index) {
                    *index = i;
                }
                return entry;
            }
        } else if (entry->nameHash == hash) {
            if (index) {
                *index = i;
            }
            return entry;
        }
    }
    return 0;
}

int func_0017FF00(const char *path, unsigned int, const void *data, unsigned int size) {
    char copy[256];
    char *start = copy + 1;
    char *end = start;
    SettingCursor cursor;
    func_00180D08(&cursor, D_0029C740);
    func_00180CD8(&cursor, D_0029C740);
    strcpy(copy, path);
    func_00180DF0(&cursor, "/");
    while (*start) {
        while (*end && *end != '/') {
            end++;
        }
        if (*end) {
            *end = 0;
        }
        Class_002C03D0 *group = cursor.group;
        if ((group->flags >> 1 & 0xF) == SETTING_KIND_INSTANCE_GROUP) {
            Class_002BEB60 *instances = static_cast<Class_002BEB60 *>(group);
            int number;
            func_0028A338(start, "%d", &number);
            if (func_001810B8(instances, number)) {
                func_001810E0(instances, number);
                return 0;
            }
            instances->number->SetInt((unsigned short)number);
            func_001809D0(instances->create);
            func_00181130(instances, number, data, size);
            // The padded label after this block shows the assert.
            GAME_ASSERT();
        }
        func_00180DF0(&cursor, start);
        start = end + 1;
        end = start;
    }
    return 1;
}

static inline void CreateSettingInstance(Class_002BEB60 *instances, unsigned short number) {
    // Both path branches have padding before their next label. On entry by name
    // only the order shows the assert.
    GAME_ASSERT();
    instances->number->SetInt(number);
    func_001809D0(instances->create);
}

static inline void RemoveSettingGroup(Class_002C03D0 *parent, Class_002C03D0 *group, short &index) {
    if (index >= 0 && index < parent->Slot8() && parent->Slot7(index) == group) {
        parent->Slot4(index);
    } else {
        index = parent->Slot5(group);
    }
}

// The loader's stream is a local, but its calls for the tag and the hash go through the
// vtable. That fits an inline function that takes any stream.
static inline void TransferBytes(Class_002C03A8 *stream, void *data, unsigned int size) {
    stream->Transfer(data, size);
}

int func_00180090(Class_002BD8E0 *file, SettingCursor *cursor, const char *, int minVersion) {
    int depth = 0;  // nesting of groups we could not enter
    Class_002C03D0 *last = 0;  // last group entered by a path
    Class_002C0380 stream(file);
    int next = 0;
    int version = stream.version;
    short index = 0;
    if (minVersion >= 0 && version < minVersion) {
        return minVersion;
    }
    while (!stream.AtEnd()) {
        unsigned char tag;
        TransferBytes(&stream, &tag, sizeof(tag));
        switch (tag & 0xF0) {
        case SETTING_PATH_TAG: {
            char path[256];
            char *start = path + 1;
            char *end = start;
            TransferSettingText(&stream, path, sizeof(path));
            func_00180DF0(cursor, "/");
            while (*start) {
                while (*end && *end != '/') {
                    end++;
                }
                if (*end) {
                    *end = 0;
                }
                if (func_0017FD10(cursor->group, start, 0, 0)) {
                    Class_002C03D0 *group = cursor->group;
                    if ((group->flags >> 1 & 0xF) == SETTING_KIND_INSTANCE_GROUP) {
                        Class_002BEB60 *instances = static_cast<Class_002BEB60 *>(group);
                        int number;
                        func_0028A338(start, "%d", &number);
                        if (func_001810B8(instances, number)) {
                            func_001810E0(instances, number);
                            return version;
                        }
                        CreateSettingInstance(instances, number);
                    }
                    func_00180DF0(cursor, start);
                    last = cursor->group;
                } else {
                    int number;
                    if (func_0028A338(start, "%d", &number) == 1 &&
                        (cursor->group->flags >> 1 & 0xF) == SETTING_KIND_INSTANCE_GROUP) {
                        Class_002BEB60 *instances = static_cast<Class_002BEB60 *>(cursor->group);
                        if (func_001810B8(instances, number)) {
                            func_001810E0(instances, number);
                            return version;
                        }
                        CreateSettingInstance(instances, number);
                        func_00180DF0(cursor, start);
                        last = cursor->group;
                    } else {
                        return -1;
                    }
                }
                start = end + 1;
                end = start;
            }
            next = 0;
            break;
        }
        case SETTING_ENTER_TAG: {
            char name[256];
            TransferSettingText(&stream, name, sizeof(name));
            if (!depth) {
                Class_002C0458 *entry = func_00180F58(cursor, name, cursor->group, index, &index);
                if (entry) {
                    func_00180D08(cursor, static_cast<Class_002C03D0 *>(entry));
                } else {
                    int number;
                    if ((cursor->group->flags >> 1 & 0xF) == SETTING_KIND_INSTANCE_GROUP &&
                        func_0028A338(name, "%d", &number) == 1) {
                        Class_002BEB60 *instances = static_cast<Class_002BEB60 *>(cursor->group);
                        CreateSettingInstance(instances, number);
                        func_00180DF0(cursor, name);
                    } else {
                        depth = 1;
                    }
                }
            } else {
                depth++;
            }
            next = 0;
            break;
        }
        case SETTING_VALUE_TAG: {
            Class_002C03D0 *group = cursor->group;
            unsigned int hash;
            unsigned int size = 0;
            TransferBytes(&stream, &hash, sizeof(hash));
            switch (tag & 0xF) {
            case 0: size = 4; break;
            case 1: size = 0x20; break;
            case 2: size = 0x40; break;
            case 3: size = 0x100; break;
            case 4: size = 0x200; break;
            case 5: size = 0x400; break;
            case 6: size = 0x800; break;
            case 7: size = 0x1000; break;
            default:
                // No padding shows this assert. Without it the function is one
                // instruction shorter, besides padding.
                GAME_ASSERT();
                break;
            }
            Class_002BABD8 payload(&stream, size);
            if (!depth) {
                unsigned short count = group->Slot8();
                // Try the file order first, then search the whole group.
                if (next < count) {
                    Class_002C0458 *entry = group->Slot7(next);
                    if (entry->nameHash == hash &&
                        (entry->flags >> 1 & 0xF) == SETTING_KIND_VALUE) {
                        Class_002C0308 *setting = static_cast<Class_002C0308 *>(entry);
                        setting->Transfer(&payload, 1);
                        // The join before the next index advances is padded.
                        GAME_ASSERT();
                        if (setting->format.bits.callback) {
                            D_0029C680[setting->format.bits.callback](setting);
                        }
                        next++;
                        break;
                    }
                }
                for (unsigned short i = 0; i < count; i++) {
                    Class_002C0458 *entry = group->Slot7(i);
                    if (entry->nameHash == hash &&
                        (entry->flags >> 1 & 0xF) == SETTING_KIND_VALUE) {
                        Class_002C0308 *setting = static_cast<Class_002C0308 *>(entry);
                        setting->Transfer(&payload, 1);
                        if (setting->format.bits.callback) {
                            D_0029C680[setting->format.bits.callback](setting);
                        }
                        next = i + 1;
                        break;
                    }
                }
            }
            break;
        }
        case SETTING_LEAVE_TAG: {
            Class_002C03D0 *old = cursor->group;
            if (!depth) {
                func_00180DF0(cursor, "..");
            } else {
                depth--;
            }
            if (old == last) {
                last = 0;
            }
            RemoveSettingGroup(cursor->group, old, index);
            next = 0;
            break;
        }
        }
    }
    if (last && last->group) {
        RemoveSettingGroup(last->group, last, index);
    }
    return version;
}

int func_00180928(Class_002C03D0 *group, Class_002C0458 *entry) {
    int count = group->Slot8();
    for (short i = 0; i < count; i++) {
        if (group->Slot7(i) == entry) {
            return i;
        }
    }
    return -1;
}
