#include "game/stdTree.h"

// Rotate left. The right child takes the node's place and the node becomes
// its left child.
void func_00175DD8(stdTree *tree, stdTreeNode *node) {
    stdTreeNode *child = node->Right();
    stdTreeNode *parent = node->Parent();
    node->SetRight(child->Left());
    if (parent == stdTree::Sentinel()) {
        tree->m_root = child;
        tree->m_root->SetParent(stdTree::Sentinel());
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
    if (parent == stdTree::Sentinel()) {
        tree->m_root = child;
        tree->m_root->SetParent(stdTree::Sentinel());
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
        tree->m_root = stdTree::Sentinel();
    }
    stdTreeNode *node = tree->m_root;
    while (node != stdTree::Sentinel()) {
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
    if (left != stdTree::Sentinel()) {
        func_00176B28(tree, left);
    }
    if (right != stdTree::Sentinel()) {
        func_00176B28(tree, right);
    }
    delete node;
}

// Add a value under a key and return its node. A key that is already in the
// tree leaves the new node unlinked, and the caller still gets it.
stdTreeNode *func_00176C58(stdTree *tree, void *value, unsigned int key) {
    stdTreeNode *node = new stdTreeNode;
    node->SetValue(value);
    func_00176FC8(tree, node, key);
    return node;
}

// Restore the colors after an insertion. A red uncle passes the problem up to
// the grandparent. Otherwise one or two rotations end it.
void func_00176CF8(stdTree *tree, stdTreeNode *node) {
    stdTreeNode *parent = node->Parent();
    if (parent != stdTree::Sentinel()) {
        while (node != tree->m_root && parent->IsRed()) {
            stdTreeNode *grandparent = parent->Parent();
            if (grandparent == stdTree::Sentinel()) {
                break;
            }
            if (parent == grandparent->Left()) {
                stdTreeNode *uncle = grandparent->Right();
                if (uncle->IsRed()) {
                    parent->func_00239168();
                    uncle->func_00239168();
                    grandparent->func_00239140();
                    node = grandparent;
                    parent = node->Parent();
                } else {
                    if (node == parent->Right()) {
                        node = parent;
                        func_00175DD8(tree, node);
                        parent = node->Parent();
                        grandparent = parent->Parent();
                    }
                    parent->func_00239168();
                    grandparent->func_00239140();
                    func_001763E8(tree, grandparent);
                    parent = node->Parent();
                }
            } else {
                stdTreeNode *uncle = grandparent->Left();
                if (uncle->IsRed()) {
                    parent->func_00239168();
                    uncle->func_00239168();
                    grandparent->func_00239140();
                    node = grandparent;
                    parent = node->Parent();
                } else {
                    if (node == parent->Left()) {
                        node = parent;
                        func_001763E8(tree, node);
                        parent = node->Parent();
                        grandparent = parent->Parent();
                    }
                    parent->func_00239168();
                    grandparent->func_00239140();
                    func_00175DD8(tree, grandparent);
                    parent = node->Parent();
                }
            }
        }
    }
    tree->m_root->func_00239168();
}

// Insert a node under a key. An equal key ends the walk and leaves the node
// unlinked. The first node of a tree stays red, because only an insertion
// below a parent restores the colors.
void func_00176FC8(stdTree *tree, stdTreeNode *node, unsigned int key) {
    if (!tree->m_root) {
        tree->m_root = stdTree::Sentinel();
    }
    stdTreeNode *child = tree->m_root;
    stdTreeNode *parent = stdTree::Sentinel();
    node->SetParent(stdTree::Sentinel());
    node->SetLeft(stdTree::Sentinel());
    node->SetRight(stdTree::Sentinel());
    node->func_00239140();
    node->m_key = key;
    while (child != stdTree::Sentinel()) {
        if (key == child->m_key) {
            return;
        }
        parent = child;
        if (key < child->m_key) {
            child = child->Left();
            // Pads the label of the other branch.
            GAME_ASSERT();
        } else {
            child = child->Right();
        }
    }
    if (parent == stdTree::Sentinel()) {
        node->SetParent(stdTree::Sentinel());
        node->SetLeft(stdTree::Sentinel());
        node->SetRight(stdTree::Sentinel());
        tree->m_root = node;
    } else {
        if (key < parent->m_key) {
            parent->SetLeft(node);
        } else {
            parent->SetRight(node);
        }
        func_00176CF8(tree, node);
    }
}

// Take a node out of the tree. A node with children gets the key and the value
// of the one that replaces it, and that one is freed instead.
void func_00177B80(stdTree *tree, stdTreeNode *node) {
    if (!tree->m_root) {
        tree->m_root = stdTree::Sentinel();
    }
    if (node->Left() == stdTree::Sentinel() && node->Right() == stdTree::Sentinel()) {
        stdTreeNode *parent = node->Parent();
        if (parent == stdTree::Sentinel()) {
            tree->m_root = stdTree::Sentinel();
        } else {
            func_001785F0(tree, node);
            if (parent->Left() == node) {
                parent->SetLeft(stdTree::Sentinel());
            } else {
                parent->SetRight(stdTree::Sentinel());
            }
        }
        delete node;
        return;
    }
    stdTreeNode *next;
    if (node->Left() == stdTree::Sentinel() && node->Right() == stdTree::Sentinel()) {
        return;
    }
    if (node->Left() != stdTree::Sentinel() && node->Right() != stdTree::Sentinel()) {
        next = node->Right();
        while (next->Left() != stdTree::Sentinel()) {
            next = next->Left();
        }
    } else if (node->Left() != stdTree::Sentinel()) {
        next = node->Left();
    } else {
        next = node->Right();
    }
    node->SetValue(next->Value());
    node->m_key = next->m_key;
    func_001785F0(tree, next);
    stdTreeNode *parent = next->Parent();
    stdTreeNode *child = next->Right() != stdTree::Sentinel() ? next->Right() : next->Left();
    if (parent->Left() == next) {
        parent->SetLeft(child);
    } else {
        parent->SetRight(child);
    }
    delete next;
}

// Restore the colors before a black node is taken out.
void func_001785F0(stdTree *tree, stdTreeNode *node) {
    while (node != tree->m_root && !node->IsRed()) {
        stdTreeNode *parent = node->Parent();
        if (node == parent->Left()) {
            stdTreeNode *sibling = parent->Right();
            if (sibling->IsRed()) {
                sibling->func_00239168();
                parent->func_00239140();
                func_00175DD8(tree, parent);
                parent = node->Parent();
                sibling = parent->Right();
            }
            if (!sibling->Right()->IsRed() && !sibling->Left()->IsRed()) {
                sibling->func_00239140();
                node = parent;
            } else {
                if (!sibling->Right()->IsRed()) {
                    sibling->func_00239140();
                    sibling->Left()->func_00239168();
                    func_001763E8(tree, sibling);
                    parent = node->Parent();
                    sibling = parent->Right();
                }
                if (parent->IsRed()) {
                    sibling->func_00239140();
                } else {
                    sibling->func_00239168();
                }
                parent->func_00239168();
                sibling->Right()->func_00239168();
                func_00175DD8(tree, parent);
                node = tree->m_root;
            }
        } else {
            stdTreeNode *sibling = parent->Left();
            if (sibling->IsRed()) {
                sibling->func_00239168();
                GAME_ASSERT();
                parent->func_00239140();
                func_001763E8(tree, parent);
                parent = node->Parent();
                sibling = parent->Left();
            }
            if (!sibling->Left()->IsRed() && !sibling->Right()->IsRed()) {
                sibling->func_00239140();
                node = parent;
            } else {
                if (!sibling->Left()->IsRed()) {
                    sibling->func_00239140();
                    sibling->Right()->func_00239168();
                    func_00175DD8(tree, sibling);
                    parent = node->Parent();
                    sibling = parent->Left();
                }
                if (parent->IsRed()) {
                    sibling->func_00239140();
                } else {
                    sibling->func_00239168();
                }
                parent->func_00239168();
                sibling->Left()->func_00239168();
                func_001763E8(tree, parent);
                node = tree->m_root;
            }
        }
    }
    node->func_00239168();
}
