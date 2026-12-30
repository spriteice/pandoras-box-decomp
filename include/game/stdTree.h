#ifndef GAME_STDTREE_H
#define GAME_STDTREE_H

struct Pool;

const unsigned int TREE_NODE_VALUE_MASK = 0x7FFFFFFF;

// The links are indexes of nodes counted from D_0029C4BC.
struct stdTreeNode {
    unsigned int m_key;             // 0x0
    unsigned int m_value;           // 0x4
    unsigned short m_parent;        // 0x8
    unsigned short m_left;          // 0xA, smaller keys
    unsigned short m_right;         // 0xC, larger keys

    // The top bit holds the red-black tree's color.
    void *Value() const {
        return (void *)(m_value & TREE_NODE_VALUE_MASK);
    }

    static void *operator new(unsigned int size);
    static void operator delete(void *p);
};

struct stdTree {
    stdTreeNode *m_root;            // 0x0, 0 until the tree is first used

    stdTree() : m_root(0) {
    }
};

extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);
extern "C" stdTreeNode *func_00176C58(stdTree *tree, void *value, unsigned int key);
extern "C" void func_00177B80(stdTree *tree, stdTreeNode *node);
// Make the pool of the nodes on a heap of its own.
extern "C" void func_00175CD0(void);

// The node pool and the base for link indexes. The pool's items start
// farther into the heap than this base.
extern Pool *D_0029C4B8;
extern stdTreeNode *D_0029C4BC;

#endif
