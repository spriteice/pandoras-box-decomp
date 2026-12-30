#include "game/heap.h"
#include "game/stdDynaString.h"
#include "game/stdDynaStringDB.h"

const unsigned int TREE_NODE_HEAP_SIZE = 0x1F6BC;
const unsigned int TREE_NODE_HEAP_ENTRIES = 64;
const int TREE_NODE_COUNT = 8000;
const unsigned int TREE_NODE_ALIGNMENT = 16;

// Hash a string as written. The caller can continue a previous hash.
unsigned int func_00175740(const char *s, unsigned int seed) {
    unsigned int hash = seed;
    while (*s) {
        hash = hash * 127 + *s++;
    }
    return hash;
}

inline char ToUpper(char c) {
    if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    return c;
}

// The same hash with lowercase letters taken as uppercase.
unsigned int func_00175780(const char *s, unsigned int seed) {
    unsigned int hash = seed;
    while (*s) {
        hash = hash * 127 + ToUpper(*s++);
    }
    return hash;
}

// Copy a name in uppercase. A name that fills the key leaves no terminator.
void func_001757D8(stdDynaString *key, const char *name) {
    for (int i = 0; i < DYNA_STRING_LENGTH; i++) {
        key->m_buf[i] = ToUpper(name[i]);
        if (!key->m_buf[i]) {
            break;
        }
    }
}

// The same as GetDynaStringNode. Both callers pass 1 for the last argument, which
// nothing reads, and use the result without a null test.
stdDynaStringNode *stdDynaStringDB::func_00175828(const char *name, int) {
    stdDynaString key;
    func_001757D8(&key, name);
    return Find(func_00175740(key.m_buf, 0));
}

// Look up the uppercase key.
stdDynaStringNode *stdDynaStringDB::GetDynaStringNode(const char *name) {
    stdDynaString key;
    func_001757D8(&key, name);
    return Find(func_00175740(key.m_buf, 0));
}

stdDynaStringNode *stdDynaStringDB::func_001758F8(unsigned int hash) {
    return Find(hash);
}

stdDynaStringDB *func_00175948() {
    return D_00304A64;
}

// The current database.
stdDynaStringDB *func_00175958() {
    return D_002FD8D8.Top();
}

// Create the global database and make it the current one.
void func_00175978() {
    D_00304A64 = new stdDynaStringDB;
    D_002FD8D8.Push(D_00304A64);
}

void func_001759D0(stdDynaStringDB *db) {
    D_002FD8D8.Push(db);
}

void func_001759F8() {
    D_002FD8D8.Pop();
}

stdDynaStringNode::stdDynaStringNode(const char *name, void *value) {
    stdDynaString key;
    func_001757D8(&key, name);
    m_hash = func_00175740(key.m_buf, 0);
    m_value = value;
}

stdDynaStringNode::stdDynaStringNode(unsigned int hash, void *value) {
    m_hash = hash;
    m_value = value;
}

int stdDynaStringDB::func_00175A70(const char *name) {
    return GetDynaStringNode(name) != 0;
}

void *stdDynaStringDB::func_00175A90(const char *name) {
    return func_00175828(name, 1)->m_value;
}

void *stdDynaStringDB::func_00175AB0(const char *name) {
    stdDynaStringNode *node = GetDynaStringNode(name);
    if (node) {
        return node->m_value;
    }
    return 0;
}

void *stdDynaStringDB::func_00175AD8(unsigned int hash) {
    stdDynaStringNode *node = func_001758F8(hash);
    void *value = 0;
    if (node) {
        value = node->m_value;
    }
    return value;
}

void stdDynaStringDB::func_00175B08(const char *name, void *value) {
    func_00175828(name, 1)->m_value = value;
}

// Only the order of the argument copies before allocation shows the assert
// here and in the insertion by hash. Both save the database pointer last.
unsigned int stdDynaStringDB::func_00175B38(const char *name, void *value) {
    GAME_ASSERT();
    stdDynaStringNode *node = new stdDynaStringNode(name, value);
    func_00176C58(&m_tree, node, node->m_hash);
    return node->m_hash;
}

unsigned int stdDynaStringDB::func_00175BA0(unsigned int hash, void *value) {
    GAME_ASSERT();
    stdDynaStringNode *node = new stdDynaStringNode(hash, value);
    func_00176C58(&m_tree, node, node->m_hash);
    return node->m_hash;
}

void stdDynaStringDB::func_00175C08(const char *name) {
    stdDynaString key;
    func_001757D8(&key, name);
    Remove(func_00175740(key.m_buf, 0));
}

void stdDynaStringDB::func_00175C78(unsigned int hash) {
    Remove(hash);
}

// The 8000 nodes leave 0x2BC bytes in the heap for overhead.
void func_00175CD0() {
    if (!D_0029C4B8) {
        // The padded join also fits an assert after restoring the heap.
        // One just after pool creation stores the pool before reading its heap.
        GAME_ASSERT();
        Heap *saved = func_0013E090();
        void *mem = func_0013DC78(D_0032F198, TREE_NODE_HEAP_SIZE, ALLOCATION_ALIGNMENT);
        Heap *heap = func_0013D710(mem, TREE_NODE_HEAP_SIZE, "RB NODE Heap",
                                   TREE_NODE_HEAP_ENTRIES);
        D_0029C4B8 = func_0013D910(heap, sizeof(stdTreeNode), TREE_NODE_COUNT, 0,
                                  TREE_NODE_ALIGNMENT);

        // Index zero is at the next boundary even if the base is aligned.
        unsigned int base = (unsigned int)D_0029C4B8->heap->base;
        unsigned int aligned = base + (TREE_NODE_ALIGNMENT - base % TREE_NODE_ALIGNMENT);
        D_0029C4BC = (stdTreeNode *)aligned;
        func_0013E0C0(saved);
    }
}

void *stdTreeNode::operator new(unsigned int) {
    return func_0013DA10(D_0029C4B8);
}

void stdTreeNode::operator delete(void *p) {
    func_0013DB18(D_0029C4B8, p);
}
