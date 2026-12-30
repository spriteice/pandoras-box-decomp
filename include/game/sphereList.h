#ifndef GAME_SPHERELIST_H
#define GAME_SPHERELIST_H

#include "game/vector.h"

struct BallHullState;

struct SphereRecord {
    Vector sphere;                  // 0x0  radius in w
    void *item;                     // 0x10
    int mask;                       // 0x14
    int wanted;                     // 0x18  masks of the spheres to pair with
};

struct SphereList {
    SphereRecord *records;          // 0x0
    int capacity;                   // 0x4
    int count;                      // 0x8

    SphereList(const char *name, int capacity);
    ~SphereList();
    void Clear();
    void Add(Vector sphere, void *item, int mask);
    int Find(Vector sphere, void **out, int max);
    int FindMasked(Vector sphere, void **out, int max, const BallHullState *state);
    int FindPairs(void **out, int max);
};

// Whether two spheres overlap. The difference starts uninitialised.
inline bool Overlaps(const Vector &a, const Vector &b) {
    Vector gap;
    gap.q = SubtractXYZ(gap.q, a.q, b.q);
    gap.q = AddRadii(gap.q, a.q, b.q);
    return GetXBits(SquaredGap(gap.q)) < 0;
}

#endif
