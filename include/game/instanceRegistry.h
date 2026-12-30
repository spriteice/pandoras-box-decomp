#ifndef GAME_INSTANCEREGISTRY_H
#define GAME_INSTANCEREGISTRY_H

#include "game/heap.h"
#include "game/stdTree.h"

// An instance in a registry. The destructor frees its saved data if present.
// The vtable pointer follows at 0x14.
struct Class_002BEAD8 {
    unsigned int unk0;              // 0x0
    unsigned int unk4;              // 0x4
    void *data;                     // 0x8
    Pool *pool;                     // 0xC
    unsigned short references;      // 0x10

    virtual ~Class_002BEAD8();
    virtual void Slot2();
};

struct Class_002BEAF8;
struct Class_002BEB60;
struct InstanceSettingNode;

// Head of the circular list of settings shared by instances. The links
// initially point to the head itself. The vtable pointer follows at 0x8.
struct Class_002BEBC0 {
    InstanceSettingNode *next;      // 0x0
    InstanceSettingNode *prev;      // 0x4

    virtual ~Class_002BEBC0();
    // Release one use of the instance.
    virtual void Slot2(Class_002BEAD8 *instance) = 0;
    // Empty here. Two derived classes pass the group's instance to slot 2.
    virtual void Slot3(Class_002BEAF8 *group);
};

// Registry for one type. The constructor puts the number and a command
// to create an instance in the type's settings group.
struct Class_002BEA98 : Class_002BEBC0 {
    int unkC;                       // 0xC   nonzero skips the saved settings lookup
    unsigned short number;          // 0x10
    char name[32];                  // 0x12  length inferred from the space before the tree
    stdTree instances;              // 0x34  keyed by number
    Class_002BEB60 *group;          // 0x38

    Class_002BEA98(const char *name);
    virtual ~Class_002BEA98();
    // Slots 2 and 3 are inherited. Create, rebuild or delete an instance.
    virtual Class_002BEAD8 *Slot4(const char *path, const char *name, unsigned short number) = 0;
    virtual void Slot5(const char *path, const char *name, Class_002BEAD8 *instance) = 0;
    virtual void Slot6(Class_002BEAD8 *instance) = 0;
};

// Return the instance for the key or null. With load set, try loading a missing key once.
extern "C" Class_002BEAD8 *func_00182BD8(Class_002BEA98 *registry, int key, int load);

#endif
