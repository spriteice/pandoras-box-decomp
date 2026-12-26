#include "game/packet.h"

// These are called out of line although they are inline, so their bodies come
// after every caller, as in serverGroup.cpp.
inline void Class_002BFD30::SetFlags(unsigned int bits) {
    flags |= bits;
}

inline void Class_002BFCF0::ResetCounts() {
    reservedQuadwords = 0;
    mostReservedQuadwords = 0;
}
