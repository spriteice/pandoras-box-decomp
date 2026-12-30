#include "game/wadLists.h"
#include "game/instanceRegistry.h"
#include "game/setting.h"
#include "game/sharedPool.h"

void func_0017ECA8(void) {
    D_0029C784 = func_0017E9B8(sizeof(SettingGroupNode));
    D_0029C788 = func_0017E9B8(sizeof(WadInstanceNode));
}

// Add a group at the front.
void func_0017ECE0(WadLists *lists, Class_002C03D0 *group) {
    SettingGroupNode *node = static_cast<SettingGroupNode *>(func_0013DA10(D_0029C784));
    node->group = group;
    node->next = lists->groups.next;
    lists->groups.next = node;
}

// Take the first node of a group out of the list.
void func_0017ED28(WadLists *lists, Class_002C03D0 *group) {
    SettingGroupNode *previous = &lists->groups;
    SettingGroupNode *node;
    for (node = lists->groups.next; &lists->groups != node; node = node->next) {
        if (node->group == group) {
            previous->next = node->next;
            func_0013DB18(D_0029C784, node);
            return;
        }
        previous = node;
    }
}

// Each group's destructor takes its node out of the list. The parent must exist.
WadLists::~WadLists() {
    for (SettingGroupNode *node = groups.next; &groups != node; node = groups.next) {
        Class_002C03D0 *group = node->group;
        group->group->Slot5(group);
    }
    while (instances.next != &instances) {
        WadInstanceNode *node = instances.next;
        Class_002BEA98 *registry = node->registry;
        Class_002BEAD8 *instance = node->instance;
        instances.next = node->next;
        func_0013DB18(D_0029C788, node);
        registry->Slot2(instance);
    }
}

// Add a registry and its instance at the front.
void func_0017EE70(WadLists *lists, Class_002BEA98 *registry, Class_002BEAD8 *instance) {
    WadInstanceNode *node = static_cast<WadInstanceNode *>(func_0013DA10(D_0029C788));
    node->registry = registry;
    node->instance = instance;
    node->next = lists->instances.next;
    lists->instances.next = node;
}

// Take the first node with both out of the list.
void func_0017EEC8(WadLists *lists, Class_002BEA98 *registry, Class_002BEAD8 *instance) {
    WadInstanceNode *previous = &lists->instances;
    WadInstanceNode *node;
    for (node = lists->instances.next; &lists->instances != node; node = node->next) {
        if (node->registry == registry && node->instance == instance) {
            previous->next = node->next;
            func_0013DB18(D_0029C788, node);
            return;
        }
        previous = node;
    }
}
