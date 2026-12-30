#include "game/timeStep.h"
#include "game/math.h"
#include "game/startup.h"
#include "game/vid.h"

#ifdef NONMATCHING
const int REFRESH_RATE = 60;
// GS mode 3 is PAL.
const int DISPLAY_MODE_50HZ = 3;
// Ticks of timer 0 in a hundredth of a refresh, at 50 Hz and at 60 Hz.
const float TICKS_PER_PERCENT_50HZ = 115.2f;
const float TICKS_PER_PERCENT_60HZ = 96.1f;

// The order and some registers differ, in 16 words. The compiler prepares three
// global addresses before the division's zero check. The original prepares them
// after it and stores the target refresh count before converting it to seconds.
void func_0017D778(void) {
    unsigned int now = ReadTimer0();
    D_0029C670 = now - D_0029C674;
    D_0029C674 = ReadTimer0();
    D_0029C654 = REFRESH_RATE / D_0029C640;
    D_0029C650 = (float)D_0029C654 / REFRESH_RATE;
    float length;
    if (D_0029C65C && !D_0029C660) {
        // How long the last frame took, from one to four refreshes.
        float percent = D_0029C670 / (D_00331078 == DISPLAY_MODE_50HZ
                                        ? TICKS_PER_PERCENT_50HZ : TICKS_PER_PERCENT_60HZ);
        float measured = Clamp(percent, 100.0f, 400.0f) / 100.0f;
        length = (float)D_0029C654 >? measured;
    } else {
        length = D_0029C654;
        D_0029C660 = 0;
    }
    D_0029C64C = length / REFRESH_RATE;
    D_0029C658 = D_0029C64C * D_0029C644 * D_0029C648;
}
#endif
