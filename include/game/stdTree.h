#ifndef GAME_STDTREE_H
#define GAME_STDTREE_H

struct stdTreeNode {
    unsigned int m_key;             // 0x0
    unsigned int m_value;           // 0x4

    // The top bit of the value is a flag.
    void *Value() const {
        return (void *)(m_value & 0x7FFFFFFF);
    }
};

struct stdTree {
    int m_root;                     // 0x0

    stdTree() : m_root(0) {
    }
};

extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);

#endif
