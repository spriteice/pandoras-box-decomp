#include "game/instanceRegistry.h"
#include "game/libc.h"
#include "game/setting.h"
#include "game/soundBank.h"
#include "game/stdTree.h"
#include "game/unknown.h"

Class_002C03D0 *func_00180BC8(SettingCursor *cursor, const char *path) {
    Class_002C03D0 *previous = cursor->group;
    const char *part = func_00180E90(cursor, path, 0);
    Class_002C0458 *found = func_0017FD10(cursor->group, part, 0, 0);
    if (!found) {
        found = func_0017FBC0(cursor->group, part);
    }
    func_00180D08(cursor, previous);
    // Only the order of the restores after the result is copied shows the assert.
    GAME_ASSERT();
    return static_cast<Class_002C03D0 *>(found);
}

Class_002C03D0 *func_00180C50(SettingCursor *cursor, const char *path) {
    Class_002C03D0 *previous = cursor->group;
    const char *part = func_00180E90(cursor, path, 0);
    Class_002C0458 *found = func_0017FD10(cursor->group, part, 0, 0);
    if (!found) {
        found = func_0017FC68(cursor->group, part);
    }
    func_00180D08(cursor, previous);
    // As in func_00180BC8, only the order of the restores shows the assert.
    GAME_ASSERT();
    return static_cast<Class_002C03D0 *>(found);
}

void func_00180CD8(SettingCursor *cursor, Class_002C03D0 *root) {
    cursor->root = root;
    if (!cursor->group) {
        func_00180D08(cursor, root);
    }
}

void func_00180D08(SettingCursor *cursor, Class_002C03D0 *group) {
    // The padded join after setting the root shows the assert. Placed after Slot6, it
    // changes the register used for that call.
    GAME_ASSERT();
    cursor->group = group;
    group->Slot6();
    if (!cursor->root) {
        cursor->root = group;
    }
    int selected = cursor->group->selected;
    if (selected >= 0 && selected < cursor->group->Slot8()) {
        cursor->entry = cursor->group->Slot7(cursor->group->selected);
    } else if (cursor->group->Slot8()) {
        cursor->entry = cursor->group->Slot7(0);
    } else {
        cursor->entry = 0;
    }
}

void func_00180DF0(SettingCursor *cursor, const char *path) {
    func_00180E90(cursor, path, 1);
}

const char *func_00180E10(char *dest, const char *src) {
    for (;;) {
        *dest = *src;
        if (*src == '/') {
            *dest = 0;
            return src + 1;
        }
        if (!*src) {
            return 0;
        }
        dest++;
        src++;
    }
}

void func_00180E50(SettingCursor *cursor, const char *name) {
    Class_002C0458 *entry = func_0017FD10(cursor->group, name, 0, 0);
    func_00180D08(cursor, static_cast<Class_002C03D0 *>(entry));
}

const char *func_00180E90(SettingCursor *cursor, const char *path, int enterLast) {
    char buffer[512];
    if (*path == '/') {
        func_00180D08(cursor, cursor->root);
        return func_00180E90(cursor, path + 1, enterLast);
    }
    const char *part;
    for (;;) {
        part = path;
        path = func_00180E10(buffer, part);
        if (!strlen(buffer)) {
            break;
        }
        if (!path) {
            if (enterLast) {
                func_00180E50(cursor, buffer);
            }
            break;
        }
        func_00180E50(cursor, buffer);
    }
    return part;
}

Class_002C0458 *func_00180F58(SettingCursor *cursor, const char *path, Class_002C03D0 *group,
                              short start, short *index) {
    char buffer[512];
    Class_002C0458 *result = cursor->root;
    if (*path == '/') {
        return func_00180F58(cursor, path + 1, cursor->root, start, index);
    }
    do {
        path = func_00180E10(buffer, path);
        if (!strlen(buffer)) {
            break;
        }
        result = func_0017FD10(group, buffer, start, index);
        if (!result) {
            return 0;
        }
        // The padded label after the loop shows the assert.
        GAME_ASSERT();
        group = static_cast<Class_002C03D0 *>(result);
    } while (path);
    return result;
}

Class_002C0458 *func_00181020(SettingCursor *cursor, const char *path) {
    const char *part = func_00180E90(cursor, path, 0);
    return func_0017FD10(cursor->group, part, 0, 0);
}

void func_00181068(void) {
    D_0029C74C = 0;
    func_0017E6B8("/System");
    func_0017E6E0(D_0029BD38);
    func_00174768();
    func_0014B570();
    D_0029C74C = 0;
}

bool func_001810B8(Class_002BEB60 *group, unsigned short number) {
    return func_001769F8(&group->registry->instances, number) != 0;
}

void func_001810E0(Class_002BEB60 *group, unsigned short number) {
    Class_002BEA98 *registry = group->registry;
    Class_002BEAD8 *instance = func_00182BD8(registry, number, 0);
    instance->references++;
    func_0017EE70(D_0029C74C, registry, instance);
}

void func_00181130(Class_002BEB60 *group, unsigned short number, const void *data, unsigned int size) {
    // Only the order of the argument copies and the first lookup shows the assert.
    GAME_ASSERT();
    Class_002BEAD8 *instance = func_00182BD8(group->registry, number, 0);
    instance->pool = func_0017E9B8(size);
    instance->data = func_0013DA10(instance->pool);
    memcpy(instance->data, data, size);
}
