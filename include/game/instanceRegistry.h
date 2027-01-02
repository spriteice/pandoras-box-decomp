#ifndef GAME_INSTANCEREGISTRY_H
#define GAME_INSTANCEREGISTRY_H

#include "game/heap.h"
#include "game/packet.h"
#include "game/stdTree.h"

struct Class_002BEAF8;

// An instance in a registry. The destructor frees its saved data if present.
// The vtable pointer follows at 0x14.
struct Class_002BEAD8 {
    unsigned int unk0;              // 0x0
    unsigned int nameHash;          // 0x4
    void *data;                     // 0x8
    Pool *pool;                     // 0xC
    unsigned short references;      // 0x10
    unsigned short number;          // 0x12

    Class_002BEAD8() {
        nameHash = 0;
        data = 0;
        pool = 0;
        references = 0;
    }

    virtual ~Class_002BEAD8() {
        if (data) {
            func_0013DB18(pool, data);
        }
    }

    // The argument type is a guess. The registry passes the group or null.
    virtual void Slot2(Class_002BEAF8 *group) {}

    // The destructor calls this out of line, so its body likely comes before this one.
    void operator delete(void *) {}
};

struct Class_002BEB60;
struct Class_002C0308;

extern Pool *D_0029C7BC;            // pool of InstanceSettingNode

// Make the pool of the nodes unless it exists.
extern "C" void func_001811A0(void);

// A link that starts out of any list.
struct InstanceSettingLink : RenderLink {
    InstanceSettingLink() {
        next = 0;
        prev = 0;
    }
};

struct InstanceSettingNode : InstanceSettingLink {
    void *operator new(unsigned int) {
        if (!D_0029C7BC) {
            func_001811A0();
        }
        return func_0013DA10(D_0029C7BC);
    }
    void operator delete(void *object) {
        func_0013DB18(D_0029C7BC, object);
    }

    Class_002C0308 *setting;        // 0x8
    int offset;                     // 0xC  byte offset in the instance, negative skips binding
};

struct InstanceSettingIterator {
    RenderLink *head;               // 0x0
    RenderLink *current;            // 0x4

    InstanceSettingIterator(RenderLink *list) {
        head = list;
        current = list->Next();
    }

    bool Done() const {
        return current == head;
    }

    InstanceSettingNode *Get() const {
        return static_cast<InstanceSettingNode *>(current);
    }

    void Advance() {
        current = current->Next();
    }
};

// Head of the circular list of settings shared by instances of one type.
// Both links point to the head when empty. The vtable pointer follows at 0x8.
struct Class_002BEBC0 : RenderLink {
    Class_002BEBC0() {
        next = this;
        prev = this;
    }

    // Add a copy of the node at the end.
    Class_002C0308 *Append(const InstanceSettingNode &node) {
        (new InstanceSettingNode(node))->InsertBefore(this);
        return node.setting;
    }

    short SettingCount() {
        short count = 0;
        for (InstanceSettingIterator it(this); !it.Done(); it.Advance()) {
            count++;
        }
        return count;
    }

    // Null at or above the count.
    Class_002C0308 *SettingAt(short index) {
        short i = 0;
        for (InstanceSettingIterator it(this); !it.Done(); it.Advance()) {
            if (i == index) {
                return it.Get()->setting;
            }
            i++;
        }
        return 0;
    }

    virtual ~Class_002BEBC0() {}
    // Release one use of the instance.
    virtual void Slot2(Class_002BEAD8 *instance) = 0;
    // Empty here. Two derived classes pass the group's instance to slot 2.
    virtual void Slot3(Class_002BEAF8 *group) {}
};

// Inferred second base at 0xC. Its fields are set before the registry's vtable.
// The registry ignores the delete flag, though the list alone honours it.
struct InstanceRegistryFields {
    int skipSavedSettings;          // 0x0
    unsigned short number;          // 0x4
    char name[32];                  // 0x6   size inferred from the gap before the tree
    stdTree instances;              // 0x28  keyed by number
    Class_002BEB60 *group;          // 0x2C

    InstanceRegistryFields() {
        skipSavedSettings = 0;
        number = 0;
    }

    // With an implicit destructor the tree cleanup stays out of line.
    ~InstanceRegistryFields() {}
    void operator delete(void *) {}
};

// Registry for one type. The constructor puts the number and a command
// to create an instance in the type's settings group.
struct Class_002BEA98 : Class_002BEBC0, InstanceRegistryFields {
    Class_002BEA98(const char *typeName);
    virtual ~Class_002BEA98();
    // Slots 2 and 3 are inherited. Create, rebuild or delete an instance.
    virtual Class_002BEAD8 *Slot4(const char *path, const char *name, unsigned short number) = 0;
    virtual void Slot5(const char *path, const char *name, Class_002BEAD8 *instance) = 0;
    virtual void Slot6(Class_002BEAD8 *instance) = 0;
};

extern "C" {
// Point the list's settings at the values of one instance and put them in its group.
void func_001811E0(Class_002BEBC0 *list, Class_002BEAF8 *group, Class_002BEAD8 *instance);
// Delete all settings of the list and their nodes.
void func_00181318(Class_002BEBC0 *list);
// Empty. Called before or between additions to a registry's list.
void func_001813A8(Class_002BEA98 *registry);

// These add a setting to the list and return it. The hash is that of the setting's name.
// The value lies in the sample instance, which gives its offset in every instance.
Class_002C0308 *func_001813B0(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value);
// The value is a float in 16 bits.
Class_002C0308 *func_001814B8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value);
Class_002C0308 *func_001815C0(Class_002BEBC0 *list, unsigned int hash, void *sample, float *value);
Class_002C0308 *func_001816C8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value);
Class_002C0308 *func_001817D8(Class_002BEBC0 *list, unsigned int hash, void *sample, int *value);
Class_002C0308 *func_001818E8(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned short *value);
Class_002C0308 *func_001819F8(Class_002BEBC0 *list, unsigned int hash, void *sample, short *value);
Class_002C0308 *func_00181B08(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned char *value);
Class_002C0308 *func_00181C18(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              signed char *value);
// Both constructors ignore the names and the last argument.
Class_002C0308 *func_00181D28(Class_002BEBC0 *list, unsigned int hash, void *sample, short *value,
                              const char **names, int last);
Class_002C0308 *func_00181E38(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              signed char *value, const char **names, int last);
// The bits of the mask, read and set as 0 or 1.
Class_002C0308 *func_00181F48(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value, unsigned int mask);
// The names are "FALSE" and "TRUE". The setting uses the low half of the word.
Class_002C0308 *func_00182048(Class_002BEBC0 *list, unsigned int hash, void *sample, int *value);
// The text in a buffer of the given size.
Class_002C0308 *func_00182070(Class_002BEBC0 *list, unsigned int hash, void *sample, char *value,
                              int size);
// The value is the address of a 32-bit hash. The size limits the text it is made from.
Class_002C0308 *func_00182178(Class_002BEBC0 *list, unsigned int hash, void *sample,
                              unsigned int *value, int size);
// Add one of four floats for each bit set in the mask, named by the name, a colon and the
// float's letter. The sixth argument is not used. Callers pass more, which are left out here.
int func_00182280(Class_002BEBC0 *list, unsigned int hash, void *sample, float *value, int mask,
                  int, const char *letters);

// Create the parent group of all instance types.
void func_00182810(void);
// Create or retain the numbered instance and add it to the current wad's lists.
Class_002BEAD8 *func_00182830(Class_002BEA98 *registry);
// Also try to load its saved settings.
void func_00182970(Class_002BEA98 *registry);
// Search by name hash, starting at a node or at the root.
Class_002BEAD8 *func_00182A10(Class_002BEA98 *registry, const char *name, stdTreeNode *node);
Class_002BEAD8 *func_00182BB0(Class_002BEA98 *registry, const char *name);
// Return the instance for the key or null. With load set, try loading a missing key once.
Class_002BEAD8 *func_00182BD8(Class_002BEA98 *registry, int key, int load);
// Remove the group and the instance with this number.
void func_00182C68(Class_002BEA98 *registry, int number);
// Add the name setting shared by the registry's instances.
void func_00182D68(Class_002BEA98 *registry);
}

#endif
