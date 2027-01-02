#ifndef GAME_VID_H
#define GAME_VID_H

const unsigned int GS_CSR = 0x12001000;
const unsigned long GS_CSR_FINISH = 1UL << 1;
const unsigned long GS_CSR_HSYNC = 1UL << 2;
const unsigned long GS_IMR_FINISH = 1UL << 9;
const int INTC_GS = 0;
const int INTC_VBLANK_START = 2;

struct DisplayMode {
    char pad0[0x20];                // 0x0
    int mode;                       // 0x20  number for sceGsResetGraph
    char pad24[0x14];               // 0x24
};

const int DISPLAY_480P = 0x50;

struct ScreenSize {
    unsigned int width;             // 0x0
    unsigned int height;            // 0x4
};

// Size of the drawing and depth buffers. func_00183820 sets both words
// from the mode.
extern ScreenSize D_002FDD58;
// Size of the display buffer, set by func_00183838.
extern ScreenSize D_002FDD50;
extern DisplayMode D_002FD900;      // NTSC, mode 2
extern DisplayMode D_002FD938;      // 480p
// GS memory of the display, in pages of 2048 words. func_00183190 lays the three
// buffers out in the order D_0032F1AC (always 0), D_0032F1A0 and D_00331074.
extern unsigned int D_0032F1A0;
extern unsigned int D_00331074;
extern unsigned int D_0032F1AC;
extern unsigned int D_0032F19C;     // ZBUF depth format, set by func_00183810
extern unsigned int D_0032F1A8;     // FRAME pixel format, set by func_00183850
extern unsigned int D_00331070;     // FRAME pixel format of the display buffer, set by func_00183850
extern int D_0033382C;              // the first page after them
extern int D_00331078;              // number of the current display mode

extern int D_0029C7C0;              // GS handler id, initially -1
extern int D_0029C7C4;              // vblank handler id, initially -1
// Changes between 0 and 1 at each vblank. Nothing found reads it. It is volatile because
// func_00182F28 finishes this update before the next, which it does not if this one is plain.
extern volatile int D_0029C7D8;
extern int D_0032F1F0;
extern int D_00331050;
extern int D_00331054;
extern volatile int D_00334F58;     // vblank count polled during a mode change

extern "C" {
int sceGsSyncV(int mode);
unsigned long sceGsPutIMR(unsigned long mask);
// Probably sceGsGetIMR. It just returns the result of GsGetIMR.
unsigned long func_00279E30(void);

int func_00182DD8(int cause);       // GS handler
void func_00182E88(void);           // install the GS handler and unmask FINISH
void func_00182EE8(void);           // mask FINISH and remove the GS handler
int func_00182F28(int cause);       // vblank handler
void func_00182F68(void);           // install the vblank handler
void func_00182FB0(void);           // remove the vblank handler
// Set the initial mode, create the packet contexts and install both handlers.
void func_00182FF0(DisplayMode *mode);
// Wait for a vblank and apply the mode.
void func_001830D8(DisplayMode *mode, int reset);
void func_00183190(DisplayMode *mode);
void func_001832E8(void);
void func_00183330(void);
}

namespace vid {
void Flip();
// Callers pass a diagnostic string. The wait ignores it in this build.
void WaitForDMAComplete(const char *name);
}

#endif
