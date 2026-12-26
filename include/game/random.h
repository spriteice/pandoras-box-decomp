#ifndef GAME_RANDOM_H
#define GAME_RANDOM_H

struct Random {
    int i97;                        // 0x0
    int j97;                        // 0x4
    float c;                        // 0x8
    float cd;                       // 0xC
    float cm;                       // 0x10
    float u[98];                    // 0x14  index zero unused
    char pad19C[4];                 // 0x19C
};

extern Random D_002CB950;

extern "C" unsigned int func_0013E3E0(Random *random);
extern "C" void func_0013E420(Random *random, unsigned int seed);
extern "C" void func_0013E460(Random *random, unsigned int ij, unsigned int kl);
// The next random number from 0 to 1, 1 excluded.
extern "C" float func_0013E5C0(Random *random);
// Scale by the unsigned count and truncate to an integer.
extern "C" int func_0013E670(Random *random, unsigned int count);

#endif
