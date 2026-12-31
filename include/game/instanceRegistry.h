#ifndef GAME_INSTANCEREGISTRY_H
#define GAME_INSTANCEREGISTRY_H

#include "game/heap.h"
#include "game/packet.h"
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
struct Class_002C0308;

extern Pool *D_0029C7BC;            // pool of InstanceSettingNode

struct InstanceSettingNode : RenderLink {
    void operator delete(void *object) {
        func_0013DB18(D_0029C7BC, object);
    }

    Class_002C0308 *setting;        // 0x8
    int offset;                     // 0xC  byte offset in the instance, negative skips binding
};

// Head of the circular list of settings shared by instances of one type.
// Both links point to the head when empty. The vtable pointer follows at 0x8.
struct Class_002BEBC0 : RenderLink {
    virtual ~Class_002BEBC0();
    // Release one use of the instance.
    virtual void Slot2(Class_002BEAD8 *instance) = 0;
    // Empty here. Two derived classes pass the group's instance to slot 2.
    virtual void Slot3(Class_002BEAF8 *group);
};

struct InstanceSettingIterator {
    RenderLink *head;               // 0x0
    RenderLink *current;            // 0x4

    InstanceSettingIterator(Class_002BEBC0 *list) {
        head = list;
        current = list->next;
    }

    bool Done() const {
        return current == head;
    }

    InstanceSettingNode *Get() const {
        return static_cast<InstanceSettingNode *>(current);
    }

    void Advance() {
        current = current->next;
    }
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

extern "C" {
// Make the pool of the nodes unless it exists.
void func_001811A0(void);
// Point the list's settings at the values of one instance and put them in its group.
void func_001811E0(Class_002BEBC0 *list, Class_002BEAF8 *group, Class_002BEAD8 *instance);
// Delete all settings of the list and their nodes.
void func_00181318(Class_002BEBC0 *list);
// Empty. Called before or between additions to a registry's list.
void func_001813A8(Class_002BEA98 *registry);

// Return the instance for the key or null. With load set, try loading a missing key once.
Class_002BEAD8 *func_00182BD8(Class_002BEA98 *registry, int key, int load);
}

#endif
