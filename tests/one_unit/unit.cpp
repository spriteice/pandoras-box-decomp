typedef int (*Operation)(int);

inline int twice(int value) {
    return value * 2;
}

static int adjust(int value) {
    return value + 3;
}

#ifndef PARTIAL
#include "first.cpp"
#endif
#include "pool.cpp"
#include "shapes.cpp"
#ifdef SWAPPED
#include "right.cpp"
#include "left.cpp"
#else
#include "left.cpp"
#include "right.cpp"
#endif
