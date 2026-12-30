#include "game/sphereList.h"
#include "game/ballHull.h"
#include "game/heap.h"

SphereList::SphereList(const char *, int size) {
    capacity = size;
    records = static_cast<SphereRecord *>(AllocateAligned(size * sizeof(SphereRecord), sizeof(Vector)));
    count = 0;
    // Only the order shows the assert. The count is cleared before the return value is set.
    GAME_ASSERT();
}

SphereList::~SphereList() {
    func_0013DB98(records);
}

void SphereList::Clear() {
    count = 0;
}

// Nothing checks the capacity.
void SphereList::Add(Vector sphere, ServerItemBase *item, int mask) {
    SphereRecord &record = records[count];
    record.mask = mask;
    record.sphere = sphere;
    record.item = item;
    count++;
}

#ifdef NONMATCHING
// The compiler reuses the register holding the low word for its sign.
// The original puts the sign in a separate register.
int SphereList::Find(Vector sphere, ServerItemBase **out, int max) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        SphereRecord &record = records[i];
        if (SphereGapSign(sphere.q, record.sphere.q) < 0) {
            if (found >= max) {
                return found;
            }
            out[found++] = record.item;
        }
    }
    return found;
}

// The same register difference as Find. Only the order of saving the sphere
// and reading the mask shows the entry assert.
int SphereList::FindMasked(Vector sphere, ServerItemBase **out, int max, const BallHullState *state) {
    GAME_ASSERT();
    int mask = state->unk0;
    if (!mask) {
        // The original ignores this result and goes on. The loop finds nothing, so a
        // zero mask returns 0 with the items already in the array.
        Find(sphere, out, max);
    }
    int found = 0;
    for (int i = 0; i < count; i++) {
        SphereRecord &record = records[i];
        if ((mask & record.mask) && SphereGapSign(sphere.q, record.sphere.q) < 0) {
            if (found >= max) {
                return found;
            }
            out[found++] = record.item;
        }
    }
    return found;
}

// Only collision lists use this search. The compiler reuses the register
// holding the low word for its sign, as in Find.
int SphereList::FindPairs(ServerItemBase **out, int max) {
    int found = 0;
    int i;
    for (i = 0; i < count; i++) {
        SphereRecord &record = records[i];
        BallHullItem *item = static_cast<BallHullItem *>(record.item);
        int wanted = 0;
        if (item->state.unk8) {
            // The join before the store of wanted is padded.
            GAME_ASSERT();
            wanted = item->state.unk0;
        }
        record.wanted = wanted;
    }
    for (i = 0; i < count; i++) {
        SphereRecord &a = records[i];
        int wanted = a.wanted;
        int mask = a.mask;
        for (int j = i + 1; j < count; j++) {
            SphereRecord &b = records[j];
            if (((wanted & b.mask) || (b.wanted & mask))
                && SphereGapSign(a.sphere.q, b.sphere.q) < 0) {
                if (found + 1 >= max) {
                    return found;
                }
                out[found++] = a.item;
                out[found++] = b.item;
            }
        }
    }
    return found;
}
#endif
