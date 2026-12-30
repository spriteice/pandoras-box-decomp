#ifndef GAME_TIMESTEP_H
#define GAME_TIMESTEP_H

extern int D_0029C640;              // target frames per second, initially 60
extern float D_0029C644;            // time scale, initially 1
extern float D_0029C648;            // func_00203F08 sets this scale while a timer runs
// The length of a frame in seconds. It starts at 1/60.
extern float D_0029C64C;
extern float D_0029C650;            // target frame length in seconds
extern int D_0029C654;              // target vblank count for func_0017A1D0
extern float D_0029C658;            // D_0029C64C with both factors
extern int D_0029C65C;              // use measured time, initially 1
extern int D_0029C660;              // if set, ignore one measurement and clear
extern unsigned int D_0029C670;     // ticks of timer 0 since the last update
extern unsigned int D_0029C674;     // second timer read at the last update

extern "C" {
// Update the length of a frame. Called at the end of sys::Boot2 and once per frame.
void func_0017D778(void);
}

#endif
