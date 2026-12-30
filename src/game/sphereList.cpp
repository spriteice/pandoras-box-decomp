#include "game/sphereList.h"
#include "game/ballHull.h"
#include "game/heap.h"

SphereList::SphereList(const char *, int size) {
    capacity = size;
    count = 0;
    records = static_cast<SphereRecord *>(AllocateAligned(size * sizeof(SphereRecord), sizeof(Vector)));
}

SphereList::~SphereList() {
    func_0013DB98(records);
}

void SphereList::Clear() {
    count = 0;
}

// Nothing checks the capacity.
void SphereList::Add(Vector sphere, void *item, int mask) {
    SphereRecord &record = records[count];
    record.mask = mask;
    record.sphere = sphere;
    record.item = item;
    count++;
}

int SphereList::Find(Vector sphere, void **out, int max) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (Overlaps(sphere, records[i].sphere)) {
            if (found >= max) {
                return found;
            }
            out[found++] = records[i].item;
        }
    }
    return found;
}

int SphereList::FindMasked(Vector sphere, void **out, int max, const BallHullState *state) {
    int mask = state->unk0;
    if (!mask) {
        // The original ignores this result and goes on. The loop finds nothing, so a
        // zero mask returns 0 with the items already in the array.
        Find(sphere, out, max);
    }
    int found = 0;
    for (int i = 0; i < count; i++) {
        SphereRecord &record = records[i];
        if ((mask & record.mask) && Overlaps(sphere, record.sphere)) {
            if (found >= max) {
                return found;
            }
            out[found++] = record.item;
        }
    }
    return found;
}

int SphereList::FindPairs(void **out, int max) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        BallHullItem *item = static_cast<BallHullItem *>(records[i].item);
        records[i].wanted = item->state.unk8 ? item->state.unk0 : 0;
    }
    for (int i = 0; i < count; i++) {
        SphereRecord &a = records[i];
        int mask = a.mask;
        int wanted = a.wanted;
        for (int j = i + 1; j < count; j++) {
            SphereRecord &b = records[j];
            if (((wanted & b.mask) || (b.wanted & mask)) && Overlaps(a.sphere, b.sphere)) {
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
