#ifndef GAME_UNKNOWN_H
#define GAME_UNKNOWN_H

struct Pool;

extern "C" {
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
// Send the packets "Black Screen Kick" and "MPEG End Copy Kick" and wait for DMA.
void func_00140AB8(void);
void func_00140C28(void);
// Empty in the original.
void func_0017E770(void);
// These three only return 0.
int func_0021FD20(void);
int func_0021FEF0(void);
int func_0021FEF8(void);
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
