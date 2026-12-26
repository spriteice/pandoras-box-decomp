#include "game/packet.h"
#include "game/vid.h"

// GS coordinates have four fractional bits. Each sprite covers one strip.
const int GS_SUBPIXEL_BITS = 4;
const int GS_PIXEL = 1 << GS_SUBPIXEL_BITS;
const int GS_HALF_PIXEL = GS_PIXEL / 2;
const int STRIP_WIDTH = 32 * GS_PIXEL;
const int COPY_REGISTER_COUNT = 10;
const int COPY_TEXTURE_LOG2 = 10;      // TEX0 describes a 1024 by 1024 texture
const unsigned int GS_ALPHA_NEVER = 0;
const unsigned int GS_FAIL_FRAME_ONLY = 1;
const unsigned int GS_Z_ALWAYS = 1;
const unsigned int GS_BLEND_FIXED = 0x64;   // (source - destination) * FIX + destination
const unsigned int GS_BLEND_REVERSE_FIXED = 0x21;    // (destination - source) * FIX + source
const unsigned int GS_BLEND_FULL = 0x80;
const unsigned int GS_ALPHA_ONE = 0x80;
const unsigned int GS_Q_ONE = 0x3F800000;
const PacketHalf GS_COLOR_NEUTRAL = (PacketHalf)GS_Q_ONE << 32 | 0x80808080;
const PacketHalf GS_COLOR_BLACK = (PacketHalf)GS_Q_ONE << 32;
const unsigned int GS_LINEAR = 0x60;        // linear magnification and minification
const unsigned int GS_CLAMP_BOTH = 5;
const unsigned int GS_MASK_ALPHA = 0xFF000000;
const unsigned int GS_SPRITE_UV = 0x316;    // textured sprite with UV coordinates, context 2
const unsigned int GS_BLEND_ENABLE = 0x40;
const unsigned int GS_LINE = 0x201;         // line in context 2

inline PacketHalf GsTex0(unsigned int page, unsigned int width64, unsigned int format,
                         unsigned int logWidth, unsigned int logHeight, unsigned int rgba) {
    return (page << 5) | (PacketHalf)width64 << 14 | (PacketHalf)format << 20
        | (PacketHalf)logWidth << 26 | (PacketHalf)logHeight << 30 | (PacketHalf)rgba << 34;
}

inline PacketHalf GsRgbaq(unsigned int r, unsigned int g, unsigned int b, unsigned int a, unsigned int q) {
    return r | (PacketHalf)g << 8 | (PacketHalf)b << 16 | (PacketHalf)a << 24 | (PacketHalf)q << 32;
}

inline void WritePackedTag(int eop, unsigned int count, unsigned int prim, GifTagWord registerCount,
                           GifTagWord registers) {
    GifTagWord *tag = (GifTagWord *)D_0032F168;
    tag[0] = (GifTagWord)(count | (eop << GIF_EOP_SHIFT));
    tag[1] = (GifTagWord)(registerCount | (prim << 15) | GIF_SET_PRIM);
    tag[2] = registers;
    tag[3] = (GifTagWord)0;
    D_0032F168 += 4;
}

inline void WritePackedPair(unsigned int x, unsigned int y) {
    unsigned int *p = D_0032F168;
    p[0] = x;
    p[1] = y;
    p[2] = 0;
    p[3] = 0;
    D_0032F168 += 4;
}

inline int StripCount(unsigned int width) {
    return (int)(width + STRIP_WIDTH - 1) / STRIP_WIDTH;
}

inline void WriteStrip(int i, int du, int step, int offset, int textureHeight, int top, int height) {
    WritePackedPair(i * du + offset, offset);
    WritePackedPair(i * step, top);
    WritePackedPair(i * du + du + offset, textureHeight + offset);
    WritePackedPair(i * step + step, height + top);
}

// The start of both copies. The alpha test always fails, so only the frame buffer is
// written. The pairs in this file are written in place, because func_001421E0 gets
// other registers with WriteRegisterValue.
inline PacketHalf *WriteCopyState(PacketHalf *p) {
    *p++ = GsZbuf(D_0032F1A0, D_0032F19C, 1);
    *p++ = GS_ZBUF_2;
    *p++ = GsTest(1, GS_ALPHA_NEVER, 0, GS_FAIL_FRAME_ONLY, 0, 0, 1, GS_Z_ALWAYS);
    *p++ = GS_TEST_2;
    *p++ = 0;
    *p++ = GS_XYOFFSET_2;
    *p++ = GsScissor(D_002FDD50.width - 1, D_002FDD50.height - 1);
    *p++ = GS_SCISSOR_2;
    *p++ = 0;
    *p++ = GS_TEXFLUSH;
    return p;
}

// Draw the drawing buffer onto itself, copy it to the display buffer half a pixel
// lower, then draw a black line across the top row.
extern "C" void func_001421E0(void) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, COPY_REGISTER_COUNT);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    p = WriteCopyState(p);
    *p++ = GS_COLOR_NEUTRAL;
    *p++ = GS_RGBAQ;
    *p++ = GS_LINEAR;
    *p++ = GS_TEX1_2;
    *p++ = GsFrame(D_0032F1AC, D_002FDD58.width >> 6, D_0032F1A8, GS_MASK_ALPHA);
    *p++ = GS_FRAME_2;
    *p++ = GsTex0(D_0032F1AC, D_002FDD58.width >> 6, D_0032F1A8,
                  COPY_TEXTURE_LOG2, COPY_TEXTURE_LOG2, 1);
    *p++ = GS_TEX0_2;
    *p++ = GS_CLAMP_BOTH;
    *p++ = GS_CLAMP_2;
    D_0032F168 = (unsigned int *)p;

    int i;
    int w = D_002FDD58.width << GS_SUBPIXEL_BITS;
    int h = D_002FDD58.height << GS_SUBPIXEL_BITS;
    int du = STRIP_WIDTH;
    int count = StripCount(w);
    int step = w / count;
    WritePackedTag(0, count, GS_SPRITE_UV, GIF_FOUR_REGISTERS, GIF_UV_XYZ2_TWICE);
    for (i = 0; i < count; i++) {
        WriteStrip(i, du, step, 0, h, 0, h);
    }

    w = D_002FDD50.width << GS_SUBPIXEL_BITS;
    step = w / count;
    int displayHeight = D_002FDD50.height << GS_SUBPIXEL_BITS;
    WriteGifTag(0, GIF_ADDRESS_DATA, 1);
    p = (PacketHalf *)D_0032F168;
    *p++ = GsFrame(D_00331074, D_002FDD50.width >> 6, D_00331070, GS_MASK_ALPHA);
    *p++ = GS_FRAME_2;
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(0, count, GS_SPRITE_UV, GIF_FOUR_REGISTERS, GIF_UV_XYZ2_TWICE);
    for (i = 0; i < count; i++) {
        WriteStrip(i, du, step, 0, h, GS_HALF_PIXEL, displayHeight);
    }

    WriteGifTag(0, GIF_ADDRESS_DATA, 1);
    p = (PacketHalf *)D_0032F168;
    *p++ = GS_COLOR_BLACK;
    *p++ = GS_RGBAQ;
    D_0032F168 = (unsigned int *)p;
    WritePackedTag(1, 2, GS_LINE, GIF_ONE_REGISTER, GIF_XYZ2);
    WritePackedPair(0, 0);
    WritePackedPair(w, 0);
    func_0013FA48();
    func_0013F5E0();
}

// Blend the drawing buffer over the display buffer. GS_BLEND_FULL replaces the picture.
extern "C" void func_001426C0(int blend) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, COPY_REGISTER_COUNT);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    p = WriteCopyState(p);
    *p++ = (PacketHalf)blend << 32 | GS_BLEND_FIXED;
    *p++ = GS_ALPHA_2;
    *p++ = GS_COLOR_NEUTRAL;
    *p++ = GS_RGBAQ;
    *p++ = GS_LINEAR;
    *p++ = GS_TEX1_2;
    *p++ = GsFrame(D_00331074, D_002FDD50.width >> 6, D_00331070, GS_MASK_ALPHA);
    *p++ = GS_FRAME_2;
    *p++ = GsTex0(D_0032F1AC, D_002FDD58.width >> 6, D_0032F1A8,
                  COPY_TEXTURE_LOG2, COPY_TEXTURE_LOG2, 1);
    *p++ = GS_TEX0_2;
    D_0032F168 = (unsigned int *)p;

    int i;
    int w = D_002FDD58.width << GS_SUBPIXEL_BITS;
    int h = D_002FDD58.height << GS_SUBPIXEL_BITS;
    int dw = D_002FDD50.width << GS_SUBPIXEL_BITS;
    int dh = D_002FDD50.height << GS_SUBPIXEL_BITS;
    int du = STRIP_WIDTH;
    int count = StripCount(w);
    int step = dw / count;
    WritePackedTag(1, count, GS_SPRITE_UV | GS_BLEND_ENABLE, GIF_FOUR_REGISTERS, GIF_UV_XYZ2_TWICE);
    for (i = 0; i < count; i++) {
        WriteStrip(i, du, step, GS_HALF_PIXEL, h, 0, dh);
    }
    func_0013FA48();
    func_0013F5E0();
}

// Blend the last displayed image, without its margin, onto the drawing buffer. Then
// copy the result to the display buffer. func_00143008 passes 0 for the softer copy.
extern "C" void func_001429E8(int plainCopy) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, COPY_REGISTER_COUNT);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    *p++ = GsZbuf(D_0032F1A0, D_0032F19C, 1);
    *p++ = GS_ZBUF_2;
    *p++ = GsTest(0, 0, 0, 0, 0, 0, 1, GS_Z_ALWAYS);
    *p++ = GS_TEST_2;
    *p++ = 0;
    *p++ = GS_XYOFFSET_2;
    *p++ = GsScissor(D_002FDD58.width - 1, D_002FDD58.height - 1);
    *p++ = GS_SCISSOR_2;
    *p++ = (PacketHalf)D_0029BFD8 << 32 | GS_BLEND_REVERSE_FIXED;
    *p++ = GS_ALPHA_2;
    *p++ = 0;
    *p++ = GS_TEXFLUSH;
    *p++ = GsRgbaq(D_0029BFCC, D_0029BFD0, D_0029BFD4, GS_ALPHA_ONE, GS_Q_ONE);
    *p++ = GS_RGBAQ;
    *p++ = GS_LINEAR;
    *p++ = GS_TEX1_2;
    unsigned int page = D_0032F1AC;
    *p++ = GsFrame(page, D_002FDD58.width >> 6, D_0032F1A8, GS_MASK_ALPHA);
    *p++ = GS_FRAME_2;
    *p++ = GsTex0(D_00331074, D_002FDD50.width >> 6, D_00331070,
                  COPY_TEXTURE_LOG2, COPY_TEXTURE_LOG2, 1);
    *p++ = GS_TEX0_2;
    D_0032F168 = (unsigned int *)p;

    int w = D_002FDD58.width << GS_SUBPIXEL_BITS;
    int h = D_002FDD58.height << GS_SUBPIXEL_BITS;
    int right = D_002FDD50.width << GS_SUBPIXEL_BITS;
    int bottom = D_002FDD50.height << GS_SUBPIXEL_BITS;
    int margin = D_0029BFDC;
    int left = margin;
    int top = margin;
    right -= margin;
    bottom -= margin;
    if (!plainCopy) {
        left += GS_PIXEL;
        top += GS_PIXEL + GS_HALF_PIXEL;
        right += GS_PIXEL;
        bottom += GS_PIXEL + GS_HALF_PIXEL;
    }

    int count = StripCount(w);
    int du = (right - left) / count;
    int step = w / count;
    WritePackedTag(1, count, GS_SPRITE_UV | GS_BLEND_ENABLE, GIF_FOUR_REGISTERS, GIF_UV_XYZ2_TWICE);
    for (int i = 0; i < count; i++) {
        WritePackedPair(left + i * du + GS_HALF_PIXEL, top + GS_HALF_PIXEL);
        WritePackedPair(i * step, 0);
        WritePackedPair(du + left + i * du + GS_HALF_PIXEL, bottom + GS_HALF_PIXEL);
        WritePackedPair(i * step + step, h);
    }
    func_0013FA48();
    func_0013F5E0();

    if (plainCopy) {
        func_001426C0(GS_BLEND_FULL);
    } else {
        func_001421E0();
    }
}
