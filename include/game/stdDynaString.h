#ifndef GAME_STDDYNASTRING_H
#define GAME_STDDYNASTRING_H

struct stdDynaString {
    char m_buf[32];                 // 0x0
};

extern "C" void func_001757D8(stdDynaString *s, const char *name);
extern "C" unsigned int func_00175740(const char *s, unsigned int seed);

#endif
