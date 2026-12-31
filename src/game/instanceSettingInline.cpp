#include "game/setting.h"

// FAKEMATCH: the original has this body in the class. Its only user, func_001813B0, is a
// near miss, so the normal build writes out the vtable only if a member is defined outside.
float Class_002C0218::GetFloat() {
    return *value / 65535.0f;
}

// FAKEMATCH: GetFloat lies with the inline methods in the original. Only func_00181C18
// creates this class. It is a near miss, so the normal build needs an out-of-line
// virtual to emit the vtable.
float Class_002BAED0::GetFloat() {
    return *value;
}
