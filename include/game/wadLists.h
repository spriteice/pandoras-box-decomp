#ifndef GAME_WADLISTS_H
#define GAME_WADLISTS_H

struct Class_002BEA98;
struct Class_002BEAD8;
struct Class_002C03D0;
struct Pool;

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
};

extern WadLists *D_0029C74C;        // the current lists, may be null
extern Pool *D_0029C784;            // nodes of the groups' list
extern Pool *D_0029C788;            // registry and instance pairs

extern "C" {
// Make the pools for the nodes of both lists.
void func_0017ECA8(void);
void func_0017ECE0(WadLists *lists, Class_002C03D0 *group);
}

#endif
