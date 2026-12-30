#include "game/wadBuffer.h"

const int WAD_NAME_SIZE = 24;
// The size in a WadEntry, written once the payload is complete.
const int WAD_SIZE_OFFSET = 4;

// The payload of the next entry starts at a multiple of 16. The size is unsigned
// here, although the constructor of SoundDriverFile compares it as a signed one.
static inline unsigned int RoundUp(unsigned int size) {
    return (size + 15) & ~15;
}

int func_0017C628(WadEntry *entry, const void *payload) {
    WadHandler handler = func_001863B8(entry->type);
    if (handler) {
        handler(entry, payload);
    }
    return RoundUp(entry->size) + sizeof(WadEntry);
}

void func_0017C688(const char *name) {
    // The original also copies this when it gets no name, and nothing fills it.
    char empty[WAD_NAME_SIZE];
    if (!name) {
        name = empty;
    }
    char *out = D_00304714 + D_00304718;
    for (int i = 0; i < WAD_NAME_SIZE; i++) {
        out[i] = name[i];
    }
    D_00304718 += WAD_NAME_SIZE;
    D_00304710 += WAD_NAME_SIZE;
}

void func_0017C6F0(const char *name, unsigned int type, unsigned int flags) {
    D_00304718 = 0;
    AppendShort(type);
    AppendShort(flags);
    AppendInt(0);
    func_0017C688(name);
    D_00304710 = 0;
}

void func_0017C768(const char *name, unsigned int type, unsigned int flags) {
    func_0017C6F0(name, type, flags);
    func_0017C808();
}

void func_0017C808(void) {
    D_00304718 = WAD_SIZE_OFFSET;
    AppendInt(D_00304710);
    func_0017C628((WadEntry *)D_00304714, D_00304714 + sizeof(WadEntry));
}
