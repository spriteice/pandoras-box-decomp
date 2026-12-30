#ifndef GAME_WADLISTS_H
#define GAME_WADLISTS_H

#include "game/heap.h"

struct Class_002BEA98;
struct Class_002BEAD8;
struct Class_002C03D0;

extern Pool *D_0029C78C;            // pool of the lists

struct SettingGroupNode {
    SettingGroupNode *next;         // 0x0
    Class_002C03D0 *group;          // 0x4
};

// When the wad goes away, slot 2 of the registry releases its instance.
struct WadInstanceNode {
    WadInstanceNode *next;          // 0x0
    Class_002BEA98 *registry;       // 0x4
    Class_002BEAD8 *instance;       // 0x8
};

// Each head is a full node. func_00186418 points both links back to their
// own head and clears the payloads. func_0017ED88 drains both lists.
struct WadLists {
    SettingGroupNode groups;        // 0x0
    WadInstanceNode instances;      // 0x8

    // Delete the groups, then release the instances.
    ~WadLists();
    void operator delete(void *object) {
        func_0013DB18(D_0029C78C, object);
    }
};

extern WadLists *D_0029C74C;        // the current lists, may be null
extern Pool *D_0029C784;            // nodes of the groups' list
extern Pool *D_0029C788;            // registry and instance pairs

extern "C" {
// Make the pools for the nodes of both lists.
void func_0017ECA8(void);
void func_0017ECE0(WadLists *lists, Class_002C03D0 *group);
void func_0017ED28(WadLists *lists, Class_002C03D0 *group);
void func_0017EE70(WadLists *lists, Class_002BEA98 *registry, Class_002BEAD8 *instance);
void func_0017EEC8(WadLists *lists, Class_002BEA98 *registry, Class_002BEAD8 *instance);
}

#endif
