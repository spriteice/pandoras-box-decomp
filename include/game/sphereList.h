#ifndef GAME_SPHERELIST_H
#define GAME_SPHERELIST_H

#include "game/vector.h"

struct BallHullState;
struct ServerItemBase;

// The collision and light servers both take the item from its link at 0x8.
struct SphereRecord {
    Vector sphere;                  // 0x0  radius in w
    ServerItemBase *item;           // 0x10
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
    void Add(Vector sphere, ServerItemBase *item, int mask);
    int Find(Vector sphere, ServerItemBase **out, int max);
    int FindMasked(Vector sphere, ServerItemBase **out, int max, const BallHullState *state);
    int FindPairs(ServerItemBase **out, int max);
};

// The sign of the squared distance minus the squared sum of the radii.
// Both masked writes share a destination. Together they replace every lane.
inline long SphereGapSign(Quadword a, Quadword b) {
    // Only the order shows this assert. Find loads the record before starting the gap.
    GAME_ASSERT();
    Quadword gap;
    SubtractXYZ(gap, a, b);
    AddRadii(gap, a, b);
    return GetXBits(SquaredGap(gap)) >> 31;
}

#endif
