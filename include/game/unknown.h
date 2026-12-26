#ifndef GAME_UNKNOWN_H
#define GAME_UNKNOWN_H

struct Pool;

typedef void (*FrameCallback)(void);

extern "C" {
unsigned int func_00175780(const char *name, unsigned int seed);
void func_00175978(void);
void func_00175CD0(void);
void func_0017E530(void);
void func_0017BFF0(void);
void func_00131A58(void);
void func_00118798(void);
void func_00182810(void);
void func_0021C788(void);
void func_0017D778(void);
void handler_00157358(void);
void func_00183360(void);
char *func_0016D148(char *p, unsigned short type, unsigned short n);
int func_00183150(unsigned int id);
int func_001D8730(void *self, int kind);
// Fade out the sound channels in the mask, or all others if fadeOut is 0, and
// bring the rest back.
void func_00175148(int fadeOut, int channelMask);
// Wait until the vblank counter reaches the target, or for the next vblank if the
// target is -1, and clear the counter.
void func_0017A1D0(int target);
// Send the packets "Black Screen Kick" and "MPEG End Copy Kick" and wait for DMA.
void func_00140AB8(void);
void func_00140C28(void);
// Rebuild the flip packet when D_0029BFEC asks for it, otherwise keep the last one.
void func_00143008(void);
// Clear the display and drawing buffers to black.
void func_001431F8(void);
// Copy the final movie image to the display buffer.
void func_00143620(void);
// Empty in the original.
void func_0017E770(void);
// Only returns 0.
int func_0021FEF8(void);
// Set the function called after each frame flip and return the previous one.
FrameCallback func_00179EF0(FrameCallback callback);
// Make a pool of 12-byte items and keep it in D_0029C4C0.
void func_00178D38(int count, int grow);
void func_0017A910(void);
void func_0017A9B0(void);
// Run the game until D_0029C4D8 is set.
void func_0017AA18(void);
void func_0017BC80(void);
// The shared pool for items of up to the given size.
Pool *func_0017E9B8(unsigned int size);
void func_001838D0(void);
void func_0021FF60(void);
}

extern int D_00302924;

#endif
