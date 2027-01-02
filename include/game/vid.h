#ifndef GAME_VID_H
#define GAME_VID_H

const unsigned int GS_CSR = 0x12001000;
const unsigned long GS_CSR_FINISH = 1UL << 1;
const unsigned long GS_CSR_HSYNC = 1UL << 2;
const unsigned long GS_IMR_FINISH = 1UL << 9;
const int INTC_GS = 0;
const int INTC_VBLANK_START = 2;

const int DISPLAY_480P = 0x50;
const unsigned int GS_PAGE_BYTES = 0x2000;

struct ScreenSize {
    unsigned int width;             // 0x0
    unsigned int height;            // 0x4
};

struct DisplayColor {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};

struct DisplayMode {
    int flags;                      // 0x0
    ScreenSize display;             // 0x4
    ScreenSize draw;                // 0xC
    unsigned int displayFormat;     // 0x14
    unsigned int drawFormat;        // 0x18
    unsigned int depthFormat;       // 0x1C
    int mode;                       // 0x20  number for sceGsResetGraph
    unsigned int frame;             // 0x24  0 for field, 1 for frame
    DisplayColor unk28;
    DisplayColor unk2C;
    float aspectRatio;              // 0x30  4:3 or 16:9
    char unk34[4];
};

extern DisplayMode D_002FD900;      // NTSC, mode 2
extern DisplayMode D_002FD938;      // 480p
extern ScreenSize D_002FDD50;       // display buffer
extern ScreenSize D_002FDD58;       // drawing and depth buffers
// Nothing found reads either color after func_00183190 copies them.
extern DisplayColor D_002FDD60;
extern DisplayColor D_002FDD68;
extern float D_0032F1B0;            // func_001B5A98 changes the aspect ratio in both modes too
extern unsigned int D_00334F5C;     // field or frame
// func_00183190 lays out GS memory in pages of 2048 words.
extern unsigned int D_0032F1AC;     // drawing buffer, always at page 0
extern unsigned int D_0032F1A0;     // depth buffer
extern unsigned int D_00331074;     // display buffer
extern unsigned int D_0032F19C;     // ZBUF depth format
extern unsigned int D_0032F1A8;     // FRAME pixel format of the drawing buffer
extern unsigned int D_00331070;     // pixel format of the display buffer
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
void sceGsResetGraph(short reset, short interlace, short mode, short frame);
void sceGsResetPath(void);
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
void func_00183360(void);
void func_001837F0(const DisplayColor &color);
void func_00183810(unsigned int depthFormat);
void func_00183820(unsigned int width, unsigned int height);
void func_00183838(unsigned int width, unsigned int height);
void func_00183850(unsigned int displayFormat, unsigned int drawFormat);
void func_00183868(unsigned int frame);
}

namespace vid {
void Flip();
// Callers pass a diagnostic string. The wait ignores it in this build.
void WaitForDMAComplete(const char *name);
}

#endif
