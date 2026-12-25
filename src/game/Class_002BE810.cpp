#include "game/Class_002BE810.h"
#include "game/libc.h"

Class_002BE810::Class_002BE810() {
    func_00138778(this);
}

Class_002BE810::~Class_002BE810() {
}

extern "C" int func_00138778(Class_002BE810 *object) {
    if (D_0029BE0C < NAMED_OBJECT_COUNT) {
        D_0032F1F8[D_0029BE0C] = object;
        D_0029BE0C++;
        return 1;
    }
    return 0;
}

extern "C" int func_001387C0(const char *name) {
    for (signed char i = 0; i < D_0029BE0C; i++) {
        if (!strncmp(name, D_0032F1F8[i]->Slot3(), 15)) {
            return i;
        }
    }
    return -1;
}

extern "C" void *func_00138870(signed char index) {
    GAME_ASSERT();
    return D_0032F1F8[index]->Slot4();
}

extern "C" const char *func_001388B0(signed char index) {
    GAME_ASSERT();
    return D_0032F1F8[index]->Slot3();
}

extern "C" void *func_001388F0(signed char index) {
    GAME_ASSERT();
    return D_0032F1F8[index]->Slot2();
}
