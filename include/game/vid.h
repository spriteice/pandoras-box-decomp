#ifndef GAME_VID_H
#define GAME_VID_H

struct DisplayMode {
    char pad0[0x20];                // 0x0
    int mode;                       // 0x20  number for sceGsResetGraph
    char pad24[0x14];               // 0x24
};

const int DISPLAY_NTSC = 2;
const int DISPLAY_480P = 0x50;

extern DisplayMode D_002FD900;      // NTSC
extern DisplayMode D_002FD938;      // 480p
extern int D_0032F1A0;              // GS addresses of the frame buffers
extern int D_00331074;
extern int D_0032F1AC;
extern int D_00331078;              // number of the current display mode
extern int D_0033382C;              // first free GS memory, in units of 32 words

// Wait for a vblank and apply the mode.
extern "C" void func_001830D8(DisplayMode *mode, int reset);

namespace vid {
void Flip();
}

#endif
