#ifndef GAME_STDTREE_H
#define GAME_STDTREE_H

struct stdTreeNode {
    unsigned int m_key;             // 0x0
    unsigned int m_value;           // 0x4
};

struct stdTree {
    int m_root;                     // 0x0
};

extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);

#endif
