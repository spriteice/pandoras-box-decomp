#include "game/heap.h"
#include "game/stdDynaString.h"
#include "game/stdDynaStringDB.h"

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
