#ifndef GAME_PERFORMANCE_COUNTER_H
#define GAME_PERFORMANCE_COUNTER_H

// Probably counts two events of the EE. The name and purpose are our reading of the control word. The
// one instance is called "fieldtest". The 0x7FFFFFFF values are probably minima.
struct PerformanceCounter {
    char pad0[0x10];                // 0x0
    unsigned int control;           // 0x10  for the performance counter control register
    int unk14;                      // 0x14
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C
    char pad20[8];                  // 0x20
    int unk28;                      // 0x28
    int unk2C;                      // 0x2C
    int unk30;                      // 0x30
    int unk34;                      // 0x34
    long unk38;                     // 0x38
    long unk40;                     // 0x40
    long unk48;                     // 0x48
    long unk50;                     // 0x50
    long unk58;                     // 0x58
    const char *name;               // 0x60
    char pad64[0x44];               // 0x64

    PerformanceCounter(const char *name, int value18, unsigned int event0, unsigned int event1);
};

extern PerformanceCounter D_002C77E0;

#endif
