#include "game/setting.h"
#include "game/stdDynaString.h"

Class_002C0458::Class_002C0458(const char *name, int kind) {
    func_00180A90(this, name, kind);
}

Class_002C0458::Class_002C0458(unsigned int hash, int kind) {
    func_00180AE8(this, hash, kind);
}

Class_002C0458::~Class_002C0458() {
}

// Groups of all three kinds use the same hash as the path lookup.
void Class_002C0458::SetName(const char *name) {
    if (name) {
        unsigned int kind = flags >> 1 & 0xF;
        if (kind == SETTING_KIND_GROUP || kind == 6 || kind == SETTING_KIND_INSTANCE_GROUP) {
            nameHash = func_00175780(name, 0);
        } else {
            nameHash = func_00175740(name, 0);
        }
    } else {
        nameHash = 0xFFFFFFFF;
    }
}

void Class_002C0458::SetHash(unsigned int hash) {
    nameHash = hash;
}
