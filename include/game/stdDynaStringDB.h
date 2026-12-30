#ifndef GAME_STDDYNASTRINGDB_H
#define GAME_STDDYNASTRINGDB_H

#include "game/assert.h"
#include "game/stdTree.h"

// What the tree holds for a name or its hash.
struct stdDynaStringNode {
    unsigned int m_hash;            // 0x0
    void *m_value;                  // 0x4

    stdDynaStringNode(const char *name, void *value);
    stdDynaStringNode(unsigned int hash, void *value);
};

// The constructor is implicit. It sets only the tree's root and stays out of line.
struct stdDynaStringDB {
    int m_notFound;                 // 0x0
    stdTree m_tree;                 // 0x4

    // Record whether the lookup failed. The null case must come first.
    stdDynaStringNode *Find(unsigned int hash) {
        stdTreeNode *found = func_001769F8(&m_tree, hash);
        stdDynaStringNode *node;
        if (!found) {
            node = 0;
        } else {
            node = static_cast<stdDynaStringNode *>(found->Value());
        }
        m_notFound = node == 0;
        return node;
    }

    // Removal assumes the key exists and leaves m_notFound alone.
    // Only the order shows the assert. Both callers read the value
    // before forming the mask that clears its top bit.
    void Remove(unsigned int hash) {
        stdTreeNode *node = func_001769F8(&m_tree, hash);
        GAME_ASSERT();
        delete static_cast<stdDynaStringNode *>(node->Value());
        func_00177B80(&m_tree, node);
    }

    stdDynaStringNode *func_00175828(const char *name, int);
    stdDynaStringNode *GetDynaStringNode(const char *name);
    stdDynaStringNode *func_001758F8(unsigned int hash);
    int func_00175A70(const char *name);
    // This getter and the setter require an existing entry.
    void *func_00175A90(const char *name);
    // Both return null on a miss. A stored value can also be null.
    // The hash lookup takes the key as supplied. Sound references hash
    // the whole name, while the name lookup copies at most DYNA_STRING_LENGTH.
    void *func_00175AB0(const char *name);
    void *func_00175AD8(unsigned int hash);
    void func_00175B08(const char *name, void *value);
    // Both insertions return the stored hash.
    unsigned int func_00175B38(const char *name, void *value);
    unsigned int func_00175BA0(unsigned int hash, void *value);
    void func_00175C08(const char *name);
    void func_00175C78(unsigned int hash);
};

// The databases in use. The stack grows down and checks no bounds.
// The original was probably a template that HeapStack also came from.
struct stdDynaStringDBStack {
    stdDynaStringDB **entries;      // 0x0
    unsigned int top;               // 0x4
    unsigned int capacity;          // 0x8

    // Only the instruction order shows the asserts in Top and Push. The one in
    // Pop has no effect here, but HeapStack::Pop needs it.
    stdDynaStringDB *Top() const {
        GAME_ASSERT();
        return entries[top];
    }

    void Push(stdDynaStringDB *db) {
        GAME_ASSERT();
        entries[--top] = db;
    }

    void Pop() {
        GAME_ASSERT();
        top++;
    }
};

extern stdDynaStringDBStack D_002FD8D8;
// The global database.
extern stdDynaStringDB *D_00304A64;

extern "C" stdDynaStringDB *func_00175948(void);
extern "C" stdDynaStringDB *func_00175958(void);
extern "C" void func_00175978(void);
extern "C" void func_001759D0(stdDynaStringDB *db);
extern "C" void func_001759F8(void);

#endif
