#ifndef GAME_FRAME_H
#define GAME_FRAME_H

typedef void (*FrameCallback)(void);

extern FrameCallback D_0029C4D4;    // called after each flip
// Starts at 1, and nothing found changes it. If it is 0, func_0017A1D0 waits for
// a vblank even when the target is already reached.
extern int D_0029C664;
extern int D_0029C668;              // ticks of timer 0 the last frame took, only written
extern int D_0029C66C;              // timer 0 ticks from sending the chain to FINISH, only written
extern volatile int D_0029C7D4;     // vblanks since the last wait, counted by func_00182F28
extern int D_0029C7DC;              // which of two buffers, changes with every flip
// Display mode flags in D_0032F1B4.
const int DISPLAY_INTERLACE = 1 << 1;
const int TIME_GS_FINISH = 1 << 2;
// The first word of the display mode. func_0017A0E0 clears bit 2 while the flip
// packet is drawn and sets it for the frame's own packets. func_00182DD8 notes how
// long the GS took only if it is set. The meaning of bit 3 is unknown.
extern int D_0032F1B4;
extern unsigned int D_00333978;     // bytes of D_0033105C the last frame used
extern unsigned int D_0033397C;     // the most a frame has used
extern int D_00334F4C;              // timer 0 at the start of the frame
extern int D_00334F50;              // whether to draw the flip packet. func_00182FF0 sets it to 1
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

// Spin for a while without touching memory. The compiler picks the register that
// counts down. The loop itself is part of the original's assembly: its head has no
// padding, which a loop statement would give it.
inline void BusyWait(unsigned int count) {
    unsigned int left;
    asm volatile(".set noreorder\n"
                 "addu %0, %1, $0\n"
                 "1: addiu %0, %0, -1\n"
                 "nop\n nop\n nop\n nop\n"
                 "bnez %0, 1b\n"
                 "nop\n"
                 "nop\n"
                 ".set reorder" : "=r"(left) : "r"(count));
}

#endif
