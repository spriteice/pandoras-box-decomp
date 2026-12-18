// wadContext::FindData: recursive search through up to six child contexts,
// falling back to a global string database. Matches with ee-gcc 2.95.3-136
// -Os -G0 -fno-exceptions.
struct stdDynaStringDB {
    int m_notFound;
};

extern "C" void *func_00175AB0(stdDynaStringDB *db, const char *name);
extern "C" stdDynaStringDB *func_00175948();

struct wadContext {
    char m_pad[0x4C];
    stdDynaStringDB *m_db;           // 0x4C
    wadContext *m_children[6];       // 0x50
    void *FindData(const char *name, int *found);
};

void *wadContext::FindData(const char *name, int *found) {
    void *data = func_00175AB0(m_db, name);
    if (!m_db->m_notFound) {
        *found = 1;
        return data;
    }
    for (int i = 0; i < 6 && m_children[i]; i++) {
        data = m_children[i]->FindData(name, found);
        if (*found) {
            return data;
        }
    }
    data = func_00175AB0(func_00175948(), name);
    if (!func_00175948()->m_notFound) {
        *found = 1;
        return data;
    }
    *found = 0;
    return 0;
}
