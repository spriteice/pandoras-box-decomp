#include "game/Class_002BA1B0.h"

// The initial value of the pool.
extern "C" Pool *func_0018AE60(void) {
    return 0;
}

// Make the pool with the first object.
void *Class_002BA1B0::operator new(unsigned int) {
    if (!D_002FDE3C) {
        D_002FDE3C = func_0017E9B8(sizeof(Class_002BA1B0));
    }
    return func_0013DA10(D_002FDE3C);
}

void Class_002BA1B0::operator delete(void *object) {
    func_0013DB18(D_002FDE3C, object);
}

extern "C" void func_0018AED0(Record_0018AED0 *record) {
    if (record->unk28 != -1) {
        record->unk18 = func_00182BD8(D_0029E208, record->unk28, 1);
    }
    if (record->unk3C != -1) {
        record->unk1C = func_00182BD8(D_0029CA00, record->unk3C, 1) + 0x18;
    } else {
        record->unk1C = 0;
    }
    record->unk80 = D_0032ED58;
}
