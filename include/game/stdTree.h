#ifndef GAME_STDTREE_H
#define GAME_STDTREE_H

// The links are indexes of nodes counted from D_0029C4BC.
struct stdTreeNode {
    unsigned int m_key;             // 0x0
    unsigned int m_value;           // 0x4
    unsigned short unk8;            // 0x8, probably the parent
    unsigned short m_left;          // 0xA, smaller keys
    unsigned short m_right;         // 0xC, larger keys

    // The top bit is a flag, probably the color of a red-black tree. The heap of
    // the nodes is named "RB NODE Heap".
    void *Value() const {
        return (void *)(m_value & 0x7FFFFFFF);
    }
};

struct stdTree {
    stdTreeNode *m_root;            // 0x0, 0 until the tree is first used

    stdTree() : m_root(0) {
    }
};

extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);

#endif
