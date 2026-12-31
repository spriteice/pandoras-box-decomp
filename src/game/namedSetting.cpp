#include "game/setting.h"

// These lie with the methods of templates, after the other ordinary functions.
Class_002BAC78::Class_002BAC78(const char *name, short *address, const char **, int)
    : Class_002C0308(name) {
    format.word = SETTING_NAMED;
    value = address;
}

Class_002BAC78::Class_002BAC78(unsigned int hash, short *address, const char **, int)
    : Class_002C0308(hash) {
    format.word = SETTING_NAMED;
    value = address;
}

Class_002BAC00::Class_002BAC00(unsigned int hash, signed char *address, const char **, int)
    : Class_002C0308(hash) {
    format.word = SETTING_NAMED;
    value = address;
}
