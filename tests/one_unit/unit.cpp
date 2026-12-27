typedef int (*Operation)(int);

inline int twice(int value) {
    return value * 2;
}

static int adjust(int value) {
    return value + 3;
}

int remember(int value) {
    static int firstValue = adjust(value);
    static int count = 1;
    return firstValue + count++;
}

#ifndef PARTIAL
#include "first.cpp"
#endif
int sample(int index) {
    static char calls;
    static int values[4];
    static int next = 3;
    ++calls;
    values[index] = next++;
    return calls + values[0];
}

#include "pool.cpp"
#include "shapes.cpp"
#ifdef SWAPPED
#include "right.cpp"
#include "left.cpp"
#else
#include "left.cpp"
#include "right.cpp"
#endif
