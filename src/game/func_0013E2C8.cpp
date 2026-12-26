#include "game/func_0013E2C8.h"
#include "game/wadContext.h"

// Set up the pointers to the array that follows the header.
extern "C" Record_0013E2C8 *func_0013E2C8(const char *name) {
    Record_0013E2C8 *record = static_cast<Record_0013E2C8 *>(func_0017A658(name));
    if (!record) {
        return 0;
    }
    record->begin = record->elements;
    record->end = &record->elements[record->count];
    return record;
}

// The same layout with larger elements.
extern "C" Record_0013E318 *func_0013E318(const char *name) {
    Record_0013E318 *record = static_cast<Record_0013E318 *>(func_0017A658(name));
    if (!record) {
        return 0;
    }
    record->begin = record->elements;
    record->end = &record->elements[record->count];
    return record;
}

// Both callers pass a pointer, two zeros and 0.1f. The float's position is unknown.
extern "C" void func_0013E368(void *object, int a, int b, float value) {
}
