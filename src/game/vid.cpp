#include "game/vid.h"
#include "game/Class_002BA1B0.h"
#include "game/assert.h"
#include "game/frame.h"
#include "game/packet.h"
#include "game/unknown.h"

// Passing the flags by value makes the compiler read them before forming
// the destination address.
inline void SetDisplayFlags(int flags) {
    D_0032F1B4 = flags;
}

// The second color also passes through a separate copy on the stack.
inline void SetSecondColor(DisplayColor color) {
    D_002FDD68 = color;
}

// A direct store swaps the temporaries for the page and its destination.
inline void SetDisplayPage(unsigned int page) {
    D_00331074 = page;
}

// Only the instruction order suggests the two asserts. Work on the flags
// starts after the prologue. The mode is stored before the depth format
// is read.
void func_00183190(DisplayMode *mode) {
    GAME_ASSERT();
    SetDisplayFlags(mode->flags);
    func_00183820(mode->draw.width, mode->draw.height);
    func_00183838(mode->display.width, mode->display.height);
    func_00183850(mode->displayFormat, mode->drawFormat);
    D_00331078 = mode->mode;
    GAME_ASSERT();
    func_00183810(mode->depthFormat);
    func_00183868(mode->frame);
    DisplayColor color = mode->unk28;
    func_001837F0(color);
    SetSecondColor(mode->unk2C);
    D_0032F1B0 = mode->aspectRatio;

    unsigned int drawArea = D_002FDD58.width * D_002FDD58.height;
    unsigned int displayArea = D_002FDD50.width * D_002FDD50.height;
    unsigned int depthPages = drawArea * func_00183150(mode->depthFormat) / GS_PAGE_BYTES;
    unsigned int drawPages = drawArea * func_00183150(mode->drawFormat) / GS_PAGE_BYTES;
    unsigned int displayPages = displayArea * func_00183150(mode->displayFormat) / GS_PAGE_BYTES;
    D_0032F1AC = 0;
    D_0032F1A0 = drawPages;
    SetDisplayPage(depthPages + drawPages);
    D_0033382C = displayPages + drawPages + depthPages;
}

inline int DisplayInterlaced() {
    return (D_0032F1B4 & DISPLAY_INTERLACE) > 0;
}

void func_001832E8(void) {
    sceGsResetGraph(0, DisplayInterlaced(), D_00331078, D_00334F5C);
    sceGsResetPath();
}

void func_00183330(void) {
    func_001832E8();
    func_00182EE8();
    func_00182FB0();
}

const unsigned int GS_PMODE = 0x12000000;
const unsigned int GS_SMODE2 = 0x12000020;
const unsigned int GS_DISPFB1 = 0x12000070;
const unsigned int GS_DISPLAY1 = 0x12000080;
const unsigned int GS_DISPFB2 = 0x12000090;
const unsigned int GS_DISPLAY2 = 0x120000A0;
const unsigned int GS_BGCOLOR = 0x120000E0;

const unsigned int GS_BUFFER_WIDTH_UNIT = 64;
const unsigned int GS_CIRCUIT_HALF_ALPHA = 0x80;
const unsigned int DISPLAY_FIELD = 0;
const unsigned int DISPLAY_480P_DOTS = 0x60E;
const unsigned int DISPLAY_NTSC_DOTS = 0xA00;
const unsigned int DISPLAY_480P_X = 0x138;
const unsigned int DISPLAY_NTSC_X = 0x27C;
const unsigned int DISPLAY_Y = 0x32;

// Each setting occupies two words. The game leaves unused bits alone
// except for the two reserved fields of the output mode.
struct GsScanMode {
    unsigned int interlace : 1;
    unsigned int frame : 1;
    unsigned int power : 2;
    unsigned int reservedLow : 28;
    unsigned int reservedHigh : 32;
};

struct GsOutputMode {
    unsigned int enable1 : 1;
    unsigned int enable2 : 1;
    unsigned int crt : 3;
    unsigned int fixedAlpha : 1;
    unsigned int readAlpha2 : 1;
    unsigned int blendBackground : 1;
    unsigned int alpha : 8;
    unsigned int reservedLow : 16;
    unsigned int reservedHigh : 32;
};

struct GsDisplayBuffer {
    unsigned int page : 9;
    unsigned int width : 6;
    unsigned int format : 5;
    unsigned int reservedLow : 12;
    unsigned int x : 11;
    unsigned int y : 11;
    unsigned int reservedHigh : 10;
};

struct GsDisplayWindow {
    unsigned int x : 12;
    unsigned int y : 11;
    unsigned int magX : 4;
    unsigned int magY : 2;
    unsigned int reservedLow : 3;
    unsigned int width : 12;
    unsigned int height : 11;
    unsigned int reservedHigh : 9;
};

struct GsBackground {
    unsigned int red : 8;
    unsigned int green : 8;
    unsigned int blue : 8;
    unsigned int reservedLow : 8;
    unsigned int reservedHigh : 32;
};

// The original keeps two copies of the width. With a direct read the compiler
// drops one or uses them the other way round, depending on where the read is.
// The height also matches when read directly.
inline unsigned int DisplayWidth() {
    return D_002FDD50.width;
}

inline unsigned int DisplayHeight() {
    return D_002FDD50.height;
}

// The setting is read as volatile, as the register is written. In the original
// the branch around the settings of circuit 1 has an empty delay slot. The
// compiler moves the first read after it into the slot when that read is plain.
inline void WriteGs(unsigned int address, const void *value) {
    *(volatile unsigned long *)address = *(const volatile unsigned long *)value;
}

// Program both read circuits for the current mode. This is the flip that
// vid::Flip calls, but it always shows the same buffer.
void func_00183360(void) {
    GsScanMode scan;
    GsOutputMode output;
    GsDisplayBuffer buffer1;
    GsDisplayWindow window1;
    GsDisplayBuffer buffer2;
    GsDisplayWindow window2;
    GsBackground background;

    scan.interlace = DisplayInterlaced();
    scan.frame = D_00334F5C;
    scan.power = 0;
    output.enable2 = 1;
    output.crt = 0;
    output.fixedAlpha = 1;
    output.readAlpha2 = 0;
    output.blendBackground = 0;
    if (D_00334F5C == DISPLAY_FIELD) {
        output.enable1 = 1;
        output.alpha = GS_CIRCUIT_HALF_ALPHA;
    } else {
        output.enable1 = 0;
        output.alpha = 0;
    }
    output.reservedLow = 0;
    output.reservedHigh = 0;

    unsigned int width = DisplayWidth();
    unsigned int height = DisplayHeight();
    buffer2.page = D_00331074;
    buffer2.width = width / GS_BUFFER_WIDTH_UNIT;
    buffer2.format = D_00331070;
    buffer2.x = 0;
    buffer2.y = 0;

    // The scale fields hold one less than the scale. 480p rounds it down, the
    // other modes round it up to fill the line.
    if (D_00331078 == DISPLAY_480P) {
        window2.x = DISPLAY_480P_X;
        window2.y = DISPLAY_Y;
        window2.magX = DISPLAY_480P_DOTS / width - 1;
        window2.magY = 0;
        window2.width = width * (DISPLAY_480P_DOTS / width) - 3;
        window2.height = height - 1;
    } else {
        window2.x = DISPLAY_NTSC_X;
        window2.y = DISPLAY_Y;
        window2.magX = (DISPLAY_NTSC_DOTS + width - 1) / width - 1;
        window2.magY = 0;
        window2.width = (DISPLAY_NTSC_DOTS + width - 1) / width * width - 1;
        if (D_00334F5C == DISPLAY_FIELD) {
            window2.height = height - 1;
        } else {
            window2.height = height * 2 - 1;
        }
    }

    // Blend adjacent lines in field mode. In frame mode the game still
    // writes both settings for the disabled circuit without filling them.
    if (output.enable1) {
        buffer1 = buffer2;
        buffer1.y++;
        window1 = window2;
        window1.height--;
    }

    WriteGs(GS_SMODE2, &scan);
    WriteGs(GS_PMODE, &output);
    WriteGs(GS_DISPFB1, &buffer1);
    WriteGs(GS_DISPLAY1, &window1);
    WriteGs(GS_DISPFB2, &buffer2);
    WriteGs(GS_DISPLAY2, &window2);
    background.red = 0;
    background.green = 0;
    background.blue = 0;
    WriteGs(GS_BGCOLOR, &background);
}

void vid::Flip() {
    func_00183360();
}

void func_001837D8(void) {
    D_0032ED58++;
}

void func_001837F0(const DisplayColor &color) {
    D_002FDD60 = color;
}

void func_00183810(unsigned int depthFormat) {
    D_0032F19C = depthFormat;
}

void func_00183820(unsigned int width, unsigned int height) {
    D_002FDD58.width = width;
    D_002FDD58.height = height;
}

void func_00183838(unsigned int width, unsigned int height) {
    D_002FDD50.width = width;
    D_002FDD50.height = height;
}

void func_00183850(unsigned int displayFormat, unsigned int drawFormat) {
    D_00331070 = displayFormat;
    D_0032F1A8 = drawFormat;
}

void func_00183868(unsigned int frame) {
    D_00334F5C = frame;
}

void vid::WaitForDMAComplete(const char *name) {
    // The padded exit from the loop shows the assert, as in Class_002BD7C8::Slot3.
    while (D_0029C7D0 == GS_FINISH_PENDING) {
        BusyWait(20000);
        GAME_ASSERT();
    }
}
