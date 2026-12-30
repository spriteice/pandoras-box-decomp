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
