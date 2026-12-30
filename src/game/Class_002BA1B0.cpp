#include "game/Class_002BA1B0.h"
#include "game/unknown.h"

// The first value of the pool. Only the initialiser calls it.
extern "C" Pool *func_0018AE60(void) {
    return 0;
}

// Get the shared pool for this size with the first object.
void *Class_002BA1B0::operator new(unsigned int) {
    if (!D_002FDE3C) {
        D_002FDE3C = func_0017E9B8(sizeof(Class_002BA1B0));
    }
    return func_0013DA10(D_002FDE3C);
}

void Class_002BA1B0::operator delete(void *object) {
    func_0013DB18(D_002FDE3C, object);
}

// Look up what the two keys of an object stand for.
extern "C" void func_0018AED0(Class_002BA1B0 *object) {
    if (object->unk28 != -1) {
        object->unk18 = func_00182BD8(D_0029E208, object->unk28, 1);
    }
    if (object->unk3C != -1) {
        Class_002BA210 *tree =
            static_cast<Class_002BA210 *>(func_00182BD8(D_0029CA00, object->unk3C, 1));
        object->unk1C = &tree->unk18;
    } else {
        object->unk1C = 0;
    }
    object->unk80 = D_0032ED58;
}
