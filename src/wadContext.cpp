#include "game/wadContext.h"

// wadContext::FindData: recursive search through up to six child contexts,
// falling back to a global string database. Matches with ee-gcc 2.95.3-136
// -Os -G0 -fno-exceptions.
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
