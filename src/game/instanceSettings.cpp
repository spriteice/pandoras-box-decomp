#include "game/instanceRegistry.h"
#include "game/setting.h"
#include "game/sharedPool.h"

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
        SetLoadCallback(setting, InstanceSettingNode::OnSettingLoaded);
        setting->group = group;
    }
}

void func_00181318(Class_002BEBC0 *list) {
    InstanceSettingIterator it(list);
    while (!it.Done()) {
        InstanceSettingNode *node = it.Get();
        it.Advance();
        delete node->setting;
        func_0013DB18(D_0029C7BC, node);
    }
    list->prev = list->next = list;
}

void func_001813A8(Class_002BEA98 *registry) {
}
