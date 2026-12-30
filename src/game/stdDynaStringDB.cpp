#include "game/stdDynaStringDB.h"
#include "game/stdDynaString.h"

// Hash a name.
unsigned int func_00175740(const char *s, int seed) {
    unsigned int hash = seed;
    while (*s) {
        hash = hash * 127 + *s++;
    }
    return hash;
}

// stdDynaStringDB::GetDynaStringNode: builds a key on the stack, hashes it,
// looks it up in a tree and records whether the lookup failed. Matches with
// ee-gcc 2.95.3-136 -Os -G0 -fno-exceptions. The hash must be its own
// statement and the null case must come first, or the code comes out
// differently.
unsigned int stdDynaStringDB::GetDynaStringNode(const char *name) {
    stdDynaString key;
    func_001757D8(&key, name);
    unsigned int hash = func_00175740(key.m_buf, 0);
    stdTreeNode *node = func_001769F8(&m_tree, hash);
    unsigned int value;
    if (!node) {
        value = 0;
    } else {
        value = node->m_value & 0x7FFFFFFF;
    }
    m_notFound = value == 0;
    return value;
}
