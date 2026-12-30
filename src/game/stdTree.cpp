#include "game/stdTree.h"

// Rotate left. The right child takes the node's place and the node becomes
// its left child.
void func_00175DD8(stdTree *tree, stdTreeNode *node) {
    stdTreeNode *child = node->Right();
    stdTreeNode *parent = node->Parent();
    node->SetRight(child->Left());
    if (parent == stdTreeNode::Sentinel()) {
        tree->m_root = child;
        tree->m_root->SetParent(stdTreeNode::Sentinel());
    } else if (parent->Left() == node) {
        parent->SetLeft(child);
    } else {
        parent->SetRight(child);
    }
    child->SetLeft(node);
}
