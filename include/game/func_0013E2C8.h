#ifndef GAME_FUNC_0013E2C8_H
#define GAME_FUNC_0013E2C8_H

struct Element_0013E2C8 {
    char pad0[0x18];
};

struct Record_0013E2C8 {
    int count;                      // 0x0
    int unk4;                       // 0x4
    Element_0013E2C8 *begin;        // 0x8
    Element_0013E2C8 *end;          // 0xC
    Element_0013E2C8 elements[1];   // 0x10  count elements
};

struct Element_0013E318 {
    char pad0[0x40];
};

struct Record_0013E318 {
    int count;                      // 0x0
    int unk4;                       // 0x4
    Element_0013E318 *begin;        // 0x8
    Element_0013E318 *end;          // 0xC
    Element_0013E318 elements[1];   // 0x10  count elements
};

extern "C" Record_0013E2C8 *func_0013E2C8(const char *name);
extern "C" Record_0013E318 *func_0013E318(const char *name);
extern "C" void func_0013E368(void *object, int a, int b, float value);

#endif
