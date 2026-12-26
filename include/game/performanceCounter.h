#ifndef GAME_PERFORMANCE_COUNTER_H
#define GAME_PERFORMANCE_COUNTER_H

// Inferred from the control bits and the two event selectors.
struct PerformanceCounter {
    char pad0[0x10];
    unsigned int control;           // 0x10
    int unk14;
    int unk18;
    int unk1C;
    char pad20[8];
    int unk28;
    int unk2C;
    int unk30;
    int unk34;
    long unk38;
    long unk40;
    long unk48;
    long unk50;
    long unk58;
    const char *name;               // 0x60
    char pad64[0x44];

    PerformanceCounter(const char *name, int count, unsigned int event0, unsigned int event1);
};

extern PerformanceCounter D_002C77E0;

#endif
