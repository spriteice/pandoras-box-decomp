#include "game/Class_002BE7D8.h"

// Release both allocations before the array destroys its elements.
Class_002BE7D8::~Class_002BE7D8() {
    delete unk4;
    delete unk8;
}
