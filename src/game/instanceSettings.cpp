#include "game/instanceRegistry.h"
#include "game/setting.h"
#include "game/sharedPool.h"
#include "game/stdDynaString.h"
#include "game/wadContext.h"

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
// half after that call. The other eight near misses that add a setting differ in the same
// way. The padded join after the test of the setting's pool shows the assert, as in
// func_00181D28.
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

Class_002C0430::Class_002C0430(const char *name, SettingCallback callback,
                               void *arg1, void *arg2, void *arg3)
    : PooledCallback(name, callback, arg1, arg2, arg3) {}

Class_002BEB60::Class_002BEB60(const char *name, Class_002C03D0 *parent)
    : Class_002C03D0(name, parent, SETTING_KIND_INSTANCE_GROUP) {
    create = 0;
    number = 0;
    registry = 0;
    index = 0;
}

#ifdef NONMATCHING
// The compiler forms the address of number before the call that allocates InstanceRefNum.
// The original forms it after that call. The branch of the pool test, that call and their
// delay slots differ, four words in all. The cause is probably that of func_001813B0.
Class_002BEA98::Class_002BEA98(const char *typeName) {
    strcpy(name, typeName);
    Class_002C03D0 *parent = static_cast<Class_002C03D0 *>(func_0017E778("/TweakTemplates"));
    group = new Class_002BEB60(name, parent);
    func_0017F448(parent, group);

    Class_002C0290 *setting = new Class_002C0290("InstanceRefNum", &number);
    group->registry = this;
    func_0017F448(group, setting);
    group->number = setting;

    Class_002C0430 *command = new Class_002C0430("Create Instance",
        reinterpret_cast<SettingCallback>(func_00182830), this, 0, 0);
    func_0017F448(group, command);
    group->create = command;
}
#endif

Class_002BEA98::~Class_002BEA98() {
}

void func_00182810(void) {
    func_0017E6B8("/TweakTemplates");
}

Class_002BEAD8 *func_00182830(Class_002BEA98 *registry) {
    // The stack layout gives upper bounds for both buffers.
    char path[64];
    char text[16];
    // Only the order shows the assert. The saves precede the first format string.
    GAME_ASSERT();
    func_0028A2B0(path, "/TweakTemplates/%s", registry->name);
    func_0028A2B0(text, "%03d", registry->number);
    Class_002BEAD8 *instance = func_00182BD8(registry, registry->number, 0);
    Class_002BEAF8 *group =
        static_cast<Class_002BEAF8 *>(func_0017FD10(registry->group, text, 0, 0));
    if (instance) {
        if (!group) {
            instance->Slot2(0);
            registry->Slot5(path, text, instance);
        } else {
            instance->Slot2(group);
            instance->references++;
        }
    } else {
        instance = registry->Slot4(path, text, registry->number);
        func_00176C58(&registry->instances, instance, registry->number);
        // The join after insertion is padded.
        GAME_ASSERT();
    }
    func_0017EE70(D_0029C74C, registry, instance);
    return instance;
}

void func_00182970(Class_002BEA98 *registry) {
    func_00182830(registry);
    if (!registry->skipSavedSettings) {
        char file[128];
        char path[128];
        func_0028A2B0(path, "/TweakTemplates/%s/%03d", registry->name, registry->number);
        func_0028A2B0(file, "%s_%03d.twk", registry->name, registry->number);
        if (!D_0029C73C) {
            func_0017E7A0(file, path, -1, 1);
        }
    }
}

Class_002BEAD8 *func_00182A10(Class_002BEA98 *registry, const char *name, stdTreeNode *node) {
    Class_002BEAD8 *instance = static_cast<Class_002BEAD8 *>(node->Value());
    if (instance && instance->nameHash == func_00175780(name, 0)) {
        return instance;
    }

    Class_002BEAD8 *result = 0;
    if (node->Left() != stdTree::Sentinel()) {
        result = func_00182A10(registry, name, node->Left());
    }
    if (result) {
        return result;
    }
    if (node->Right() != stdTree::Sentinel()) {
        result = func_00182A10(registry, name, node->Right());
    }
    return result;
}

Class_002BEAD8 *func_00182BB0(Class_002BEA98 *registry, const char *name) {
    if (registry->instances.m_root) {
        return func_00182A10(registry, name, registry->instances.m_root);
    }
    return 0;
}

Class_002BEAD8 *func_00182BD8(Class_002BEA98 *registry, int key, int load) {
    stdTreeNode *node = func_001769F8(&registry->instances, key);
    if (node) {
        // Padding after this return aligns the test of load.
        GAME_ASSERT();
        return static_cast<Class_002BEAD8 *>(node->Value());
    }
    if (load) {
        unsigned short saved = registry->number;
        registry->number = key;
        func_00182970(registry);
        registry->number = saved;
        return func_00182BD8(registry, key, 0);
    }
    return 0;
}

void func_00182C68(Class_002BEA98 *registry, int number) {
    char text[16];
    func_0028A2B0(text, "%03d", number);
    Class_002C0458 *entry = func_0017FD10(registry->group, text, 0, 0);
    if (entry) {
        registry->group->Slot5(entry);
    }

    stdTreeNode *node = func_001769F8(&registry->instances, number);
    if (node) {
        WadLists *lists = CurrentWad()->lists;
        if (lists) {
            func_0017EEC8(lists, registry, static_cast<Class_002BEAD8 *>(node->Value()));
        }
        registry->Slot6(static_cast<Class_002BEAD8 *>(node->Value()));
        func_00177B80(&registry->instances, node);
    }
}

void func_00182D68(Class_002BEA98 *registry) {
    Class_002BEAD8 sample;
    // Computed with func_00175740("Instance Name", 0). The text is absent from the executable.
    func_00182178(registry, 0x55B00CF6, &sample, &sample.nameHash, 16);
}
