#include "game/stdDynaStringDB.h"
#include "game/stdDynaString.h"

// Hash a string as written. The caller can continue a previous hash.
unsigned int func_00175740(const char *s, unsigned int seed) {
    unsigned int hash = seed;
    while (*s) {
        hash = hash * 127 + *s++;
    }
    return hash;
}

// Look up the uppercased key and record a failed lookup.
// The hash needs its own statement and the null case must come first.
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
