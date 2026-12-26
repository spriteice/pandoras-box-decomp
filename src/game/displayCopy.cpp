#include "game/packet.h"
#include "game/vid.h"

// Copies of the drawing buffer to the display buffer. Each draws the picture as
// textured sprites, in strips 32 pixels wide. Coordinates are in 1/16 pixel.

const int STRIP_WIDTH = 32 << 4;
const unsigned int GS_TEST_COLOR_ONLY = 0x31001;    // alpha test never passes, failing pixels write only color
const PacketHalf GS_COLOR_NEUTRAL = 0x3F80000080808080;
const PacketHalf GS_COLOR_BLACK = (PacketHalf)0x3F800000 << 32;
const unsigned int GS_LINEAR = 0x60;
const unsigned int GS_CLAMP_BOTH = 5;
const unsigned int GS_MASK_ALPHA = 0xFF000000;
const unsigned int GIF_SPRITES = 0x418B4000;        // four registers, PRIM sprite, texture, UV, context 2
const unsigned int GIF_SPRITES_BLENDED = 0x41AB4000;
const unsigned int GIF_LINE = 0x1100C000;           // one register, PRIM line, context 2
const unsigned int GIF_UV_XYZ2_TWICE = 0x5353;
const unsigned int GIF_XYZ2 = 5;

// The texture is 1024 x 1024 and has alpha.
inline PacketHalf GsTex0(unsigned int page, unsigned int width64, unsigned int format) {
    return (page << 5) | (PacketHalf)width64 << 14 | (PacketHalf)format << 20 | (PacketHalf)10 << 26
        | (PacketHalf)10 << 30 | (PacketHalf)1 << 34;
}

inline void WritePackedTag(int eop, unsigned int registers, unsigned int count, unsigned int prim) {
    unsigned int *tag = D_0032F168;
    tag[0] = count | (eop << GIF_EOP_SHIFT);
    tag[1] = prim;
    tag[2] = registers;
    tag[3] = 0;
    D_0032F168 += 4;
}

inline void WritePackedPair(unsigned int *&p, unsigned int x, unsigned int y) {
    p[0] = x;
    p[1] = y;
    p[2] = 0;
    p[3] = 0;
    p += 4;
}

inline int StripCount(unsigned int width) {
    return (int)((width << 4) + STRIP_WIDTH - 1) / STRIP_WIDTH;
}

inline void WriteStrips(int count, int step, int texelOffset, unsigned int textureHeight, unsigned int top,
                        unsigned int bottom) {
    for (int i = 0; i < count; i++) {
        GAME_ASSERT();
        unsigned int *p = D_0032F168;
        WritePackedPair(p, texelOffset + i * STRIP_WIDTH, texelOffset);
        WritePackedPair(p, i * step, top);
        WritePackedPair(p, texelOffset + (i + 1) * STRIP_WIDTH, textureHeight + texelOffset);
        WritePackedPair(p, (i + 1) * step, bottom);
        D_0032F168 = p;
    }
}

// First the drawing buffer onto itself, then onto the display buffer half a pixel
// lower, then a black line over the top row.
extern "C" void func_001421E0(void) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, 10);
    unsigned int width = D_002FDD58.width;
    unsigned int height = D_002FDD58.height;
    int count = StripCount(width);
    int step = (int)(width << 4) / count;
    PacketHalf *p = (PacketHalf *)D_0032F168;
    WriteRegisterValue(p, GsZbuf(D_0032F1A0, D_0032F19C, 1), GS_ZBUF_2);
    WriteRegisterValue(p, GS_TEST_COLOR_ONLY, GS_TEST_2);
    WriteRegisterValue(p, 0, GS_XYOFFSET_2);
    WriteRegisterValue(p, GsScissor(D_002FDD50.width - 1, D_002FDD50.height - 1), GS_SCISSOR_2);
    WriteRegisterValue(p, 0, GS_TEXFLUSH);
    WriteRegisterValue(p, GS_COLOR_NEUTRAL, GS_RGBAQ);
    WriteRegisterValue(p, GS_LINEAR, GS_TEX1_2);
    WriteRegisterValue(p, GsFrame(D_0032F1AC, width >> 6, D_0032F1A8, GS_MASK_ALPHA), GS_FRAME_2);
    WriteRegisterValue(p, GsTex0(D_0032F1AC, width >> 6, D_0032F1A8), GS_TEX0_2);
    WriteRegisterValue(p, GS_CLAMP_BOTH, GS_CLAMP_2);
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(0, GIF_UV_XYZ2_TWICE, count, GIF_SPRITES);
    WriteStrips(count, step, 0, height << 4, 0, height << 4);

    int displayWidth = D_002FDD50.width << 4;
    step = displayWidth / count;
    WriteGifTag(0, GIF_ADDRESS_DATA, 1);
    p = (PacketHalf *)D_0032F168;
    WriteRegisterValue(p, GsFrame(D_00331074, D_002FDD50.width >> 6, D_00331070, GS_MASK_ALPHA), GS_FRAME_2);
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(0, GIF_UV_XYZ2_TWICE, count, GIF_SPRITES);
    WriteStrips(count, step, 0, height << 4, 8, (D_002FDD50.height << 4) + 8);

    WriteGifTag(0, GIF_ADDRESS_DATA, 1);
    p = (PacketHalf *)D_0032F168;
    WriteRegisterValue(p, GS_COLOR_BLACK, GS_RGBAQ);
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(1, GIF_XYZ2, 2, GIF_LINE);
    unsigned int *line = D_0032F168;
    WritePackedPair(line, 0, 0);
    WritePackedPair(line, displayWidth, 0);
    D_0032F168 = line;
    func_0013FA48();
    func_0013F5E0();
}

// Blend the drawing buffer over the display buffer. 0x80 replaces the picture.
extern "C" void func_001426C0(int blend) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, 10);
    unsigned int width = D_002FDD58.width;
    unsigned int height = D_002FDD58.height;
    unsigned int displayWidth = D_002FDD50.width;
    unsigned int displayHeight = D_002FDD50.height;
    int count = StripCount(width);
    int step = (int)(displayWidth << 4) / count;
    PacketHalf *p = (PacketHalf *)D_0032F168;
    WriteRegisterValue(p, GsZbuf(D_0032F1A0, D_0032F19C, 1), GS_ZBUF_2);
    WriteRegisterValue(p, GS_TEST_COLOR_ONLY, GS_TEST_2);
    WriteRegisterValue(p, 0, GS_XYOFFSET_2);
    WriteRegisterValue(p, GsScissor(displayWidth - 1, displayHeight - 1), GS_SCISSOR_2);
    WriteRegisterValue(p, 0, GS_TEXFLUSH);
    WriteRegisterValue(p, (PacketHalf)blend << 32 | 0x64, GS_ALPHA_2);
    WriteRegisterValue(p, GS_COLOR_NEUTRAL, GS_RGBAQ);
    WriteRegisterValue(p, GS_LINEAR, GS_TEX1_2);
    WriteRegisterValue(p, GsFrame(D_00331074, displayWidth >> 6, D_00331070, GS_MASK_ALPHA), GS_FRAME_2);
    WriteRegisterValue(p, GsTex0(D_0032F1AC, width >> 6, D_0032F1A8), GS_TEX0_2);
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(1, GIF_UV_XYZ2_TWICE, count, GIF_SPRITES_BLENDED);
    WriteStrips(count, step, 8, height << 4, 0, displayHeight << 4);
    func_0013FA48();
    func_0013F5E0();
}
