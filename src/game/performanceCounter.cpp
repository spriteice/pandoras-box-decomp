#include "game/performanceCounter.h"

const unsigned int COUNTER_USER_MODE = (1 << 4) | (1 << 14);
const unsigned int COUNTER_ENABLE = 1U << 31;
const int COUNTER_INITIAL_VALUE = 0x7FFFFFFF;

// Set the control word, the name and the statistics. The control word has the EE's bits for both
// counters in user mode and for counting. What value18 means is not known. Of the forms tried,
// only this order and grouping of the statements gives the original's order of stores.
PerformanceCounter::PerformanceCounter(const char *name, int value18, unsigned int event0,
                                       unsigned int event1) {
    control = event0 | COUNTER_USER_MODE;
    control |= event1;
    control |= COUNTER_ENABLE;
    unk14 = 0;
    unk28 = unk2C = COUNTER_INITIAL_VALUE;
    unk30 = unk34 = 0;
    unk48 = COUNTER_INITIAL_VALUE;
    unk50 = 0;
    unk38 = unk40 = 0;
    unk58 = 0;
    unk18 = unk1C = value18;
    this->name = name;
}
