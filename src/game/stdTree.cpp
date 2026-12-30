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

// Rotate right. The left child takes the node's place and the node becomes
// its right child. The side test is written the other way round from the
// left rotation. No single form of it matches both.
void func_001763E8(stdTree *tree, stdTreeNode *node) {
    stdTreeNode *child = node->Left();
    stdTreeNode *parent = node->Parent();
    node->SetLeft(child->Right());
    if (parent == stdTreeNode::Sentinel()) {
        tree->m_root = child;
        tree->m_root->SetParent(stdTreeNode::Sentinel());
    } else if (node == parent->Right()) {
        parent->SetRight(child);
    } else {
        parent->SetLeft(child);
    }
    child->SetRight(node);
}

// Find the node with this key, or return null.
stdTreeNode *func_001769F8(stdTree *tree, unsigned int key) {
    if (!tree->m_root) {
        tree->m_root = stdTreeNode::Sentinel();
    }
    stdTreeNode *node = tree->m_root;
    while (node != stdTreeNode::Sentinel()) {
        if (key == node->m_key) {
            return node;
        }
        if (key < node->m_key) {
            node = node->Left();
        } else {
            node = node->Right();
        }
    }
    return 0;
}

// Delete a node and everything below it.
void func_00176B28(stdTree *tree, stdTreeNode *node) {
    stdTreeNode *left = node->Left();
    stdTreeNode *right = node->Right();
    if (left != stdTreeNode::Sentinel()) {
        func_00176B28(tree, left);
    }
    if (right != stdTreeNode::Sentinel()) {
        func_00176B28(tree, right);
    }
    delete node;
}
