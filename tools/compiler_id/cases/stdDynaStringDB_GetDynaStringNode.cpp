// @addr 0x175890 @size 0x64
// stdDynaStringDB::GetDynaStringNode: builds a key on the stack, hashes it,
// looks it up in a tree and records whether the lookup failed.
// Matches with ee-gcc 2.95.3-136 -Os. The hash must be its own statement and
// the null case must come first, or the code comes out differently.
struct stdDynaString {
    char m_buf[32];
};

struct stdTreeNode {
    unsigned int m_key;
    unsigned int m_value;
};

struct stdTree {
    int m_root;
};

extern "C" void func_001757D8(stdDynaString *s, const char *name);
extern "C" unsigned int func_00175740(stdDynaString *s, int seed);
extern "C" stdTreeNode *func_001769F8(stdTree *tree, unsigned int key);

struct stdDynaStringDB {
    int m_notFound;
    stdTree m_tree;
    unsigned int GetDynaStringNode(const char *name);
};

unsigned int stdDynaStringDB::GetDynaStringNode(const char *name) {
    stdDynaString key;
    func_001757D8(&key, name);
    unsigned int hash = func_00175740(&key, 0);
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
