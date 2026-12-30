#include "game/libc.h"
#include "game/setting.h"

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
