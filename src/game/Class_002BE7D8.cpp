#include "game/Class_002BE7D8.h"

// Release both allocations. The array member then frees its storage.
Class_002BE7D8::~Class_002BE7D8() {
    delete unk4;
    delete unk8;
}
