#ifndef GAME_TIMESTEP_H
#define GAME_TIMESTEP_H

extern int D_0029C640;              // frames per second to aim for
extern float D_0029C644;            // two factors on the speed of the game's time
extern float D_0029C648;
// The length of a frame in seconds. It starts at 1/60.
extern float D_0029C64C;
extern float D_0029C650;            // the length in seconds to aim for
extern int D_0029C654;              // refreshes per frame to aim for
extern float D_0029C658;            // D_0029C64C with both factors
extern int D_0029C65C;              // whether the time the last frame took counts
extern int D_0029C660;              // set to leave out the next measurement
extern unsigned int D_0029C670;     // ticks of timer 0 since the last update
extern unsigned int D_0029C674;     // timer 0 at the last update

extern "C" {
// Update the length of a frame. Called once after startup and then every frame.
void func_0017D778(void);
}

#endif
