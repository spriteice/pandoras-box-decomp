#include "game/instanceRegistry.h"
#include "game/setting.h"
#include "game/sharedPool.h"
#include "game/stdDynaString.h"

void func_001811A0(void) {
    if (!D_0029C7BC) {
        D_0029C7BC = func_0017E9B8(sizeof(InstanceSettingNode));
    }
}

void func_001811E0(Class_002BEBC0 *list, Class_002BEAF8 *group, Class_002BEAD8 *instance) {
    for (InstanceSettingIterator it(list); !it.Done(); it.Advance()) {
        InstanceSettingNode *node = it.Get();
        if (node->offset < 0) {
            continue;
        }
        Class_002C0308 *setting = node->setting;
        setting->SetValue(reinterpret_cast<char *>(instance) + node->offset);
        SetLoadCallback(setting, Class_002BEAF8::OnSettingLoaded);
        setting->group = group;
    }
}

void func_00181318(Class_002BEBC0 *list) {
    InstanceSettingIterator it(list);
    while (!it.Done()) {
        InstanceSettingNode *node = it.Get();
        it.Advance();
        delete node->setting;
        delete node;
    }
    list->next = list;
    list->prev = list;
}

void func_001813A8(Class_002BEA98 *registry) {
}

#ifdef NONMATCHING
// The compiler swaps the saved registers of the hash and the value, and loads the node
// pool's address before the call that allocates the setting. The original loads its high
// half after that call. The other eight near misses here differ in the same way. The padded
// join after the test of the setting's pool shows the assert, as in func_00181D28.
Class_002C0308 *func_001813B0(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C0218(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001814B8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C01A0(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001815C0(Class_002BEBC0 *list, unsigned int hash, void *sample, float *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BACF0(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001816C8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAD68(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001817D8(Class_002BEBC0 *list, unsigned int hash, void *sample, int *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BADE0(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001818E8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C0290(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_001819F8(Class_002BEBC0 *list, unsigned int hash, void *sample, short *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAE58(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_00181B08(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned char *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAF48(hash, value);
    return list->Append(node);
}

// Differs from the original like func_001813B0.
Class_002C0308 *func_00181C18(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              signed char *value) {
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAED0(hash, value);
    return list->Append(node);
}
#endif

Class_002C0308 *func_00181D28(Class_002BEBC0 *list, unsigned int hash, void *sample, short *value,
                              const char **names, int last) {
    // The padded join after the test of the setting's pool shows the assert.
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAC78(hash, value, names, last);
    return list->Append(node);
}

Class_002C0308 *func_00181E38(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              signed char *value, const char **names, int last) {
    // The padded join after the test of the setting's pool shows the assert.
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002BAC00(hash, value, names, last);
    return list->Append(node);
}

Class_002C0308 *func_00181F48(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value, unsigned int mask) {
    // As in func_00181D28, the padded join shows the assert.
    GAME_ASSERT();
    InstanceSettingNode node;
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C0128(hash, value, mask);
    return list->Append(node);
}

Class_002C0308 *func_00182048(Class_002BEBC0 *list, unsigned int hash, void *sample, int *value) {
    return func_00181D28(list, hash, sample, reinterpret_cast<short *>(value), settingBoolNames, 0);
}

Class_002C0308 *func_00182070(Class_002BEBC0 *list, unsigned int hash, void *sample, char *value,
                              int size) {
    InstanceSettingNode node;
    // The padded join shows the assert, and the order of the first instructions its place.
    GAME_ASSERT();
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C00B0(hash, value, size, false);
    return list->Append(node);
}

Class_002C0308 *func_00182178(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value, int size) {
    InstanceSettingNode node;
    // As in func_00182070.
    GAME_ASSERT();
    node.offset = reinterpret_cast<char *>(value) - static_cast<char *>(sample);
    node.setting = new Class_002C00B0(hash, reinterpret_cast<char *>(value), size, true);
    return list->Append(node);
}

int func_00182280(Class_002BEBC0 *list, unsigned int hash, void *sample, float *value, int mask,
                  int, const char *letters) {
    // Only the order of the argument copies shows the assert.
    GAME_ASSERT();
    for (int i = 0; i < 4; i++) {
        if (mask & (1 << i)) {
            char text[3];
            text[0] = ':';
            text[1] = letters[i];
            text[2] = 0;
            func_001815C0(list, func_00175740(text, hash), sample, &value[i]);
        }
    }
    return 0;
}

Class_002C0458 *Class_002BEAF8::Slot7(int index) {
    int shared = registry->SettingCount();
    if (index >= shared) {
        return Class_002C03D0::Slot7(index - shared);
    }
    return registry->SettingAt(index);
}

void Class_002BEAF8::Slot9(int index) {
    int shared = registry->SettingCount();
    if (index >= shared) {
        Class_002C03D0::Slot9(index - shared);
    }
}

void Class_002BEAF8::Slot4(short index) {
    if (index >= registry->SettingCount()) {
        Class_002C03D0::Slot5(Slot7(index));
    }
}

short Class_002BEAF8::Slot5(Class_002C0458 *entry) {
    int shared = registry->SettingCount();
    int index = func_00180928(this, entry);
    if (index >= shared) {
        Class_002C03D0::Slot4(index);
    }
    return index;
}
