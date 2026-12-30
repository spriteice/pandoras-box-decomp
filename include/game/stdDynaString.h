#ifndef GAME_STDDYNASTRING_H
#define GAME_STDDYNASTRING_H

const int DYNA_STRING_LENGTH = 24;

// An uppercase key. The callers' stack frames would also fit 32 characters.
struct stdDynaString {
    char m_buf[DYNA_STRING_LENGTH]; // 0x0
};

extern "C" unsigned int func_00175740(const char *s, unsigned int seed);
extern "C" unsigned int func_00175780(const char *s, unsigned int seed);
extern "C" void func_001757D8(stdDynaString *key, const char *name);

#endif
