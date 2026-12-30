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

// Three kinds use another hash. One is the kind of a group and 6 is made by
// func_0017E6E0. What 5 is stays unknown.
void Class_002C0458::SetName(const char *name) {
    if (name) {
        unsigned int kind = flags >> 1 & 0xF;
        if (kind == SETTING_KIND_GROUP || kind == 6 || kind == 5) {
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
