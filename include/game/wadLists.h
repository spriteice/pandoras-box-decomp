#ifndef GAME_WADLISTS_H
#define GAME_WADLISTS_H

struct Class_002C03D0;
struct Pool;

struct SettingGroupNode {
    SettingGroupNode *next;         // 0x0
    Class_002C03D0 *group;          // 0x4
};

// func_00186418 allocates this 20-byte object with the wad's database.
// func_0017ED88 drains two lists with heads at offsets 0 and 8.
struct WadLists {
    SettingGroupNode *groups;       // 0x0  newest first, ends at the address of the lists
};

extern WadLists *D_0029C74C;        // the current lists, may be null
extern Pool *D_0029C784;            // nodes of the groups' list
extern Pool *D_0029C788;            // nodes of the second list

extern "C" {
// Make the pools for the nodes of both lists.
void func_0017ECA8(void);
void func_0017ECE0(WadLists *lists, Class_002C03D0 *group);
}

#endif
