#ifndef GAME_VID_H
#define GAME_VID_H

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

extern "C" {
// Set the first mode at startup, among other things.
void func_00182FF0(DisplayMode *mode);
// Wait for a vblank and apply the mode.
void func_001830D8(DisplayMode *mode, int reset);
void func_00183330(void);
}

namespace vid {
void Flip();
// Callers pass a diagnostic string. The wait ignores it in this build.
void WaitForDMAComplete(const char *name);
}

#endif
