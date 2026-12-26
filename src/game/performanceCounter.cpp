#include "game/performanceCounter.h"

const unsigned int COUNTER_USER_MODE = (1 << 4) | (1 << 14);
const unsigned int COUNTER_ENABLE = 1U << 31;
const int COUNTER_INITIAL_MINIMUM = 0x7FFFFFFF;

// Clear the statistics. The control word has the EE's bits for both counters in user mode and
// for counting. The order and grouping of the statements follow the original's stores.
PerformanceCounter::PerformanceCounter(const char *name, int count, unsigned int event0,
                                       unsigned int event1) {
    control = event0 | COUNTER_USER_MODE;
    control |= event1;
    control |= COUNTER_ENABLE;
    unk14 = 0;
    unk28 = unk2C = COUNTER_INITIAL_MINIMUM;
    unk30 = unk34 = 0;
    unk48 = COUNTER_INITIAL_MINIMUM;
    unk50 = 0;
    unk38 = unk40 = 0;
    unk58 = 0;
    unk18 = unk1C = count;
    this->name = name;
}
