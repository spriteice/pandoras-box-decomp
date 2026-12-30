#include "game/wadLists.h"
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
