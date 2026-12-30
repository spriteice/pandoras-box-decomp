#ifndef GAME_FRAME_H
#define GAME_FRAME_H

typedef void (*FrameCallback)(void);

extern FrameCallback D_0029C4D4;    // called after each flip
extern int D_0029C654;              // vblanks per frame, set by func_0017D778
// Starts at 1, and nothing found changes it. If it is 0, func_0017A1D0 waits for
// a vblank even when the target is already reached.
extern int D_0029C664;
extern int D_0029C668;              // ticks of timer 0 the last frame took, only written
extern volatile int D_0029C7D4;     // vblanks since the last wait, counted by func_00182F28
extern int D_0029C7DC;              // which of two buffers, changes with every flip
// Bit 2 is set while a flip's packets are drawn, and func_00182DD8 tests it. The
// meaning of bit 3 is unknown.
extern int D_0032F1B4;
extern unsigned int D_00333978;     // bytes of D_0033105C the last frame used
extern unsigned int D_0033397C;     // the most a frame has used
extern int D_00334F4C;              // timer 0 at the start of the frame
extern int D_00334F50;              // whether to draw the flip packet, set by func_00182FF0
extern int D_00334F54;              // timer 0 when the chain was sent

extern "C" {
// Set the function called after each frame flip and return the previous one.
FrameCallback func_00179EF0(FrameCallback callback);
void func_0017A0E0(void);
// Wait until the vblank counter reaches the target, or for the next vblank if the
// target is -1, and clear the counter. A target already reached does not wait
// unless D_0029C664 is 0.
void func_0017A1D0(int target);
void func_0017A380(void);
// Count the frame in D_0032ED58.
void func_001837D8(void);
// Switches 480p on or off, among other things. Returns 0.
int func_0021FDA0(void);
}

// Spin for a while without touching memory.
inline void BusyWait(unsigned int count) {
    asm(".set noreorder\n"
        "addu $2, %0, $0\n"
        "1: nop\n nop\n nop\n nop\n"
        "bnez $2, 1b\n"
        "addiu $2, $2, -1\n"
        ".set reorder" : : "r"(count) : "$2");
}

#endif
