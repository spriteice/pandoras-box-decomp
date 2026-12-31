#include "game/setting.h"

// FAKEMATCH: the original has this body in the class. Its only user, func_001813B0, is a
// near miss, so the normal build writes out the vtable only if a member is defined outside.
float Class_002C0218::GetFloat() {
    return *value / 65535.0f;
}
