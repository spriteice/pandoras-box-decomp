#ifndef GAME_SYS_H
#define GAME_SYS_H

namespace sys {
void Boot2();
}

extern "C" {
// Called after the main loop. Ends the sound and pad libraries, among other things.
void func_0017A9B0(void);
// One pass of the main loop.
void func_0017A9E8(void);
}

#endif
