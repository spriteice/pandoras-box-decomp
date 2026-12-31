#ifndef GAME_STDTREE_H
#define GAME_STDTREE_H

#include "game/assert.h"

struct Pool;
struct stdTreeNode;

const unsigned int TREE_NODE_VALUE_MASK = 0x7FFFFFFF;
const unsigned int TREE_NODE_RED = 0x80000000;

// The node that stands for an empty link. It is made when first needed.
extern stdTreeNode *D_0029C4B4;
// The node pool and the base for link indexes. The pool's items start
// farther into the heap than this base.
extern Pool *D_0029C4B8;
extern stdTreeNode *D_0029C4BC;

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

    // Returns the bit itself. As a bool, func_00176CF8 is shorter.
    unsigned int IsRed() const {
        return m_value & TREE_NODE_RED;
    }

    // Keeps the color.
    void SetValue(void *value) {
        m_value = ((unsigned int)value & TREE_NODE_VALUE_MASK) | (m_value & TREE_NODE_RED);
    }

    static void *operator new(unsigned int size);
    static void operator delete(void *p);

    // The byte distance is unsigned. Pointer subtraction gives a signed index.
    static unsigned int IndexOf(const stdTreeNode *node) {
        return ((unsigned int)node - (unsigned int)D_0029C4BC) / sizeof(stdTreeNode);
    }

    // Order matters. Calls to methods defined later in the class stay out of line.
    static stdTreeNode *const &CreateSentinel() {
        D_0029C4B4 = new stdTreeNode;
        D_0029C4B4->m_key = 0;
        D_0029C4B4->m_value = 0;
        unsigned int index = IndexOf(D_0029C4B4);
        D_0029C4B4->m_parent = index;
        D_0029C4B4->m_left = index;
        D_0029C4B4->m_right = index;
        D_0029C4B4->func_00239168();
        return D_0029C4B4;
    }

    // Returns the pointer by reference, the tree's own accessor by value.
    // func_00176FC8 shows the difference in SetParent, where the address of
    // the pointer stays in a register. SetLeft and SetRight match with both.
    static stdTreeNode *const &Sentinel() {
        return D_0029C4B4 ? D_0029C4B4 : CreateSentinel();
    }

    stdTreeNode *Parent() const {
        return &D_0029C4BC[m_parent];
    }

    stdTreeNode *Left() const {
        return &D_0029C4BC[m_left];
    }

    stdTreeNode *Right() const {
        return &D_0029C4BC[m_right];
    }

    void SetParent(stdTreeNode *parent) {
        if (this != Sentinel()) {
            m_parent = IndexOf(parent);
        }
    }

    // Both SetLeft calls in the right rotation pad the join after the
    // child's sentinel lookup. The final SetLeft in the left rotation
    // matches with or without the assert.
    void SetLeft(stdTreeNode *child) {
        if (this != Sentinel()) {
            GAME_ASSERT();
            if (child != Sentinel()) {
                child->SetParent(this);
            }
            m_left = IndexOf(child);
        }
    }

    // The assert pads the join after the child's sentinel lookup in
    // both SetRight calls in the left rotation.
    void SetRight(stdTreeNode *child) {
        if (this != Sentinel()) {
            GAME_ASSERT();
            if (child != Sentinel()) {
                child->SetParent(this);
            }
            m_right = IndexOf(child);
        }
    }

    stdTreeNode() {
        m_left = m_right = m_parent = 0;
        m_value = 0;
        func_00239140();
        m_key = 0;
    }

    // Color the node red. The sentinel stays black.
    void func_00239140() {
        if (this != D_0029C4B4) {
            m_value |= TREE_NODE_RED;
        }
    }

    // In func_001785F0 the join after coloring the parent of a red left
    // sibling is padded. An assert inside the guard explains it. The other
    // arm matches either way. A separate setter is a guess. Putting the
    // assert in func_00239140 makes func_00176CF8 too long.
    void SetRed() {
        if (this != D_0029C4B4) {
            GAME_ASSERT();
            m_value |= TREE_NODE_RED;
        }
    }

    // Color the node black.
    void func_00239168() {
        m_value &= TREE_NODE_VALUE_MASK;
    }

    void CopyColor(const stdTreeNode *node) {
        if (node->IsRed()) {
            func_00239140();
        } else {
            func_00239168();
        }
    }
};

struct stdTree {
    stdTreeNode *m_root;            // 0x0, 0 until the tree is first used

    stdTree() : m_root(0) {
    }

    // Delete the nodes without clearing the root or freeing the values.
    ~stdTree();

    // By value. With the node's accessor here the rotations, the search and
    // the insertion do not match.
    static stdTreeNode *Sentinel() {
        if (!D_0029C4B4) {
            stdTreeNode::CreateSentinel();
        }
        return D_0029C4B4;
    }
};

extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);
extern "C" stdTreeNode *func_00176C58(stdTree *tree, void *value, unsigned int key);
extern "C" void func_00176CF8(stdTree *tree, stdTreeNode *node);
extern "C" void func_00176FC8(stdTree *tree, stdTreeNode *node, unsigned int key);
extern "C" void func_00177B80(stdTree *tree, stdTreeNode *node);
extern "C" void func_001785F0(stdTree *tree, stdTreeNode *node);
// Make the pool of the nodes on a heap of its own.
extern "C" void func_00175CD0(void);

extern "C" void func_00175DD8(stdTree *tree, stdTreeNode *node);
extern "C" void func_001763E8(stdTree *tree, stdTreeNode *node);
extern "C" void func_00176B28(stdTree *tree, stdTreeNode *node);

inline stdTree::~stdTree() {
    if (m_root) {
        func_00176B28(this, m_root);
    }
}

#endif
