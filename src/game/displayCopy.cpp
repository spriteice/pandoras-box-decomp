#include "game/math.h"
#include "game/packet.h"
#include "game/timeStep.h"
#include "game/vid.h"

// GS coordinates have four fractional bits. Each sprite covers one strip.
const int GS_SUBPIXEL_BITS = 4;
const int GS_PIXEL = 1 << GS_SUBPIXEL_BITS;
const int GS_HALF_PIXEL = GS_PIXEL / 2;
const int STRIP_WIDTH = 32 * GS_PIXEL;
const int COPY_REGISTER_COUNT = 10;
const int COPY_TEXTURE_LOG2 = 10;      // TEX0 describes a 1024 by 1024 texture
// Playback sets up 640 by 480. The final copy samples only the first 448 rows.
const int MOVIE_COPY_WIDTH = 640;
const int MOVIE_COPY_HEIGHT = 448;
const unsigned int GS_ALPHA_NEVER = 0;
const unsigned int GS_FAIL_FRAME_ONLY = 1;
const unsigned int GS_Z_ALWAYS = 1;
const unsigned int GS_BLEND_FIXED = 0x64;   // (source - destination) * FIX + destination
const unsigned int GS_BLEND_REVERSE_FIXED = 0x21;    // (destination - source) * FIX + source
const unsigned int GS_BLEND_FULL = 0x80;
const unsigned int GS_BLEND_HALF = 0x40;
const unsigned int GS_BLEND_SOURCE_ALPHA = 0x44;    // (source - destination) * alpha + destination
const unsigned int GS_ALPHA_ONE = 0x80;
const unsigned int GS_Q_ONE = 0x3F800000;
const PacketHalf GS_COLOR_NEUTRAL = (PacketHalf)GS_Q_ONE << 32 | 0x80808080;
const PacketHalf GS_COLOR_BLACK = (PacketHalf)GS_Q_ONE << 32;
const unsigned int GS_LINEAR = 0x60;        // linear magnification and minification
const unsigned int GS_CLAMP_BOTH = 5;
const unsigned int GS_MASK_ALPHA = 0xFF000000;
const unsigned int GS_SPRITE_UV = 0x316;    // textured sprite with UV coordinates, context 2
const unsigned int GS_BLEND_ENABLE = 0x40;
const unsigned int GS_SPRITE = 0x206;       // plain sprite, context 2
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

// Start an effect.
extern "C" void func_00142DA0(const DisplayEffect *effect) {
    D_002CBC00 = *effect;
    D_0029BFC8 = 0.0f;
    D_0029BFE0 = 2;
    D_0029BFE4 = D_002CBC00.durations[0] + D_002CBC00.durations[1] + D_002CBC00.durations[2];
}

#ifdef NONMATCHING
// Only the order shows the assert. The original loads both margins after the color.
inline Quadword Mix(const Vector &a, const Vector &b, float t) {
    Quadword start = a.q;
    Vector difference;
    difference.q = Subtract(b.q, start);
    Quadword color = Add(ScaleRow(difference, PackX(t)), start);
    GAME_ASSERT();
    return color;
}

// The original converts within one FPU register, the compiler into a second one. In all
// three segments the compiler also gives the start margin its own address, which moves
// the padding. With values in place of the references it does not, but then the
// function is too short for a near miss.
inline int Mix(const int &a, const int &b, float t) {
    return (int)((float)(b - a) * t + (float)a);
}

// Set one of the values that func_001429E8 reads. The original converts within one FPU
// register and stores from a general register. The compiler stores from a second FPU
// register. The original forms the first three addresses after the value, which
// suggests a helper.
inline void SetChannel(unsigned int &channel, float value) {
    channel = (int)value;
}

// Step the effect. It differs from the original in the conversions to int and in the
// address of the start margins, see Mix and SetChannel.
extern "C" void func_00142E00(void) {
    float t = D_0029BFC8;
    D_0029BFC8 = t + D_0029C64C;
    Vector color;
    int margin;
    if (D_002CBC00.durations[0] > 0.0f && t < D_002CBC00.durations[0]) {
        float f = t / D_002CBC00.durations[0];
        color.q = Mix(D_002CBC00.colors[0], D_002CBC00.colors[1], f);
        margin = Mix(D_002CBC00.margins[0], D_002CBC00.margins[1], f);
    } else {
        t -= D_002CBC00.durations[0];
        if (D_002CBC00.durations[1] > 0.0f && t < D_002CBC00.durations[1]) {
            float f = t / D_002CBC00.durations[1];
            color.q = Mix(D_002CBC00.colors[1], D_002CBC00.colors[2], f);
            margin = Mix(D_002CBC00.margins[1], D_002CBC00.margins[2], f);
        } else {
            t -= D_002CBC00.durations[1];
            if (D_002CBC00.durations[2] > 0.0f && t < D_002CBC00.durations[2]) {
                float f = t / D_002CBC00.durations[2];
                color.q = Mix(D_002CBC00.colors[2], D_002CBC00.colors[3], f);
                margin = Mix(D_002CBC00.margins[2], D_002CBC00.margins[3], f);
            } else {
                color = D_002CBC00.colors[3];
                margin = D_002CBC00.margins[3];
            }
        }
    }
    const float channelMax = 255.0f;
    Quadword scale = PackX(channelMax);
    SetChannel(D_0029BFCC, GetX(MultiplyXByX(color.q, scale)));
    SetChannel(D_0029BFD0, GetY(MultiplyYByX(color.q, scale)));
    SetChannel(D_0029BFD4, GetZ(MultiplyZByX(color.q, scale)));
    SetChannel(D_0029BFD8, GetW(MultiplyWByX(color.q, PackX(GS_BLEND_FULL))));
    D_0029BFDC = margin;
}
#endif

// Rebuild the flip packet when D_0029BFEC asks for it, otherwise keep the last one.
extern "C" void func_00143008(void) {
    if (D_0029BFE4 > 0.0f) {
        D_0029BFEC = 1;
        D_0029BFE4 = AtLeast(D_0029BFE4 - D_0029C64C, 0.0f);
    } else {
        D_0029BFE4 = 0.0f;
        if (D_0029BFE0 != D_0029BFE8) {
            D_0029BFEC = 1;
            D_0029BFE0 = D_0029BFE8;
        }
    }
    if (!D_0029BFEC) {
        return;
    }
    RestartPacketContext();
    D_0029BFEC = 0;
    if (D_0029BFC8 >= 0.0f) {
        func_00142E00();
    } else {
        D_0029BFC8 = -1.0f;
    }
    switch (D_0029BFE0) {
    case 0:
        func_001426C0(GS_BLEND_FULL);
        break;
    case 1:
        if (D_00331078 == DISPLAY_480P) {
            func_001426C0(GS_BLEND_FULL);
        } else {
            func_001421E0();
        }
        break;
    case 2:
        func_001429E8(D_0029BFE8 == 1 && D_00331078 != DISPLAY_480P ? 0 : 1);
        D_0029BFEC = 1;
        break;
    case 3:
        func_001426C0(GS_BLEND_HALF);
        break;
    }
    func_00140878();
    func_0013F648();
}

inline void WriteRectangle(unsigned int width, unsigned int height) {
    WritePacketWord(0);
    func_0013FA20();
    WritePackedTag(1, 1, GS_SPRITE, GIF_TWO_REGISTERS, GIF_XYZ2_TWICE);
    WritePackedPair(0, 0);
    WritePackedPair(width, height);
    func_0013FA48();
    func_0013F5E0();
}

// Draw black rectangles over the display and drawing buffers. The second also clears the
// depth buffer. The clip rectangle keeps the display buffer's size for both.
extern "C" void func_001431F8(void) {
    D_0029BFEC = 1;
    RestartPacketContext();
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    const int clearRegisterCount = 11;
    WriteGifTag(1, GIF_ADDRESS_DATA, clearRegisterCount);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    *p++ = GsFrame(D_00331074, (D_002FDD50.width >> 6) & GS_FRAME_WIDTH_MASK, D_00331070, 0);
    *p++ = GS_FRAME_2;
    *p++ = GsZbuf(D_0032F1A0, D_0032F19C, 1);
    *p++ = GS_ZBUF_2;
    *p++ = 0;
    *p++ = GS_XYOFFSET_2;
    *p++ = GsScissor(D_002FDD50.width - 1, D_002FDD50.height - 1);
    *p++ = GS_SCISSOR_2;
    *p++ = GsTest(0, 0, 0, 0, 0, 0, 1, GS_Z_ALWAYS);
    *p++ = GS_TEST_2;
    *p++ = GS_TEXA_BLACK_TRANSPARENT;
    *p++ = GS_TEXA;
    *p++ = 1;
    *p++ = GS_PRMODECONT;
    *p++ = 1;
    *p++ = GS_COLCLAMP;
    *p++ = 0;
    *p++ = GS_DTHE;
    *p++ = GS_BLEND_SOURCE_ALPHA;
    *p++ = GS_ALPHA_2;
    *p++ = GsRgbaq(0, 0, 0, GS_ALPHA_ONE, GS_Q_ONE);
    *p++ = GS_RGBAQ;
    D_0032F168 = (unsigned int *)p;
    func_0013FA48();
    func_0013F5E0();

    func_0013F540(DMA_CNT);
    unsigned int width = D_002FDD50.width << GS_SUBPIXEL_BITS;
    unsigned int height = D_002FDD50.height << GS_SUBPIXEL_BITS;
    WriteRectangle(width, height);

    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(1, GIF_ADDRESS_DATA, 2);
    p = (PacketHalf *)D_0032F168;
    *p++ = GsFrame(D_0032F1AC, (D_002FDD58.width >> 6) & GS_FRAME_WIDTH_MASK, D_0032F1A8, 0);
    *p++ = GS_FRAME_2;
    *p++ = GsZbuf(D_0032F1A0, D_0032F19C, 0);
    *p++ = GS_ZBUF_2;
    D_0032F168 = (unsigned int *)p;
    func_0013FA48();
    func_0013F5E0();

    func_0013F540(DMA_CNT);
    width = D_002FDD58.width << GS_SUBPIXEL_BITS;
    height = D_002FDD58.height << GS_SUBPIXEL_BITS;
    WriteRectangle(width, height);
    func_00140878();
    func_0013F648();
}

// Write the texture and screen coordinates of two opposite corners of a sprite.
inline void WriteTexturedRectangle(int u0, int v0, int x0, int y0, int u1, int v1, int x1, int y1) {
    WritePackedPair(u0, v0);
    WritePackedPair(x0, y0);
    WritePackedPair(u1, v1);
    WritePackedPair(x1, y1);
}

// Copy the last movie image from the depth buffer's pages to the display buffer.
// Draw the lower half first and ask for a fresh flip packet on the next kick.
extern "C" void func_00143620(void) {
    D_0029BFEC = 1;
    RestartPacketContext();
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    WriteGifTag(0, GIF_ADDRESS_DATA, COPY_REGISTER_COUNT);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    p = WriteCopyState(p);
    *p++ = (PacketHalf)GS_BLEND_FULL << 32 | GS_BLEND_FIXED;
    *p++ = GS_ALPHA_2;
    *p++ = GS_COLOR_NEUTRAL;
    *p++ = GS_RGBAQ;
    *p++ = GS_LINEAR;
    *p++ = GS_TEX1_2;
    unsigned int page = D_00331074;
    *p++ = GsFrame(page, D_002FDD50.width >> 6, D_00331070, GS_MASK_ALPHA);
    *p++ = GS_FRAME_2;
    *p++ = GsTex0(D_0032F1A0, MOVIE_COPY_WIDTH >> 6, D_0032F1A8,
                  COPY_TEXTURE_LOG2, COPY_TEXTURE_LOG2, 1);
    *p++ = GS_TEX0_2;
    D_0032F168 = (unsigned int *)p;

    int w = D_002FDD50.width << GS_SUBPIXEL_BITS;
    int h = D_002FDD50.height << GS_SUBPIXEL_BITS;
    int half = h >> 1;
    const int movieWidth = MOVIE_COPY_WIDTH << GS_SUBPIXEL_BITS;
    const int movieHeight = MOVIE_COPY_HEIGHT << GS_SUBPIXEL_BITS;
    WritePackedTag(1, 2, GS_SPRITE_UV | GS_BLEND_ENABLE, GIF_FOUR_REGISTERS, GIF_UV_XYZ2_TWICE);
    WriteTexturedRectangle(GS_HALF_PIXEL, movieHeight / 2 + GS_HALF_PIXEL, 0, half,
                           movieWidth + GS_HALF_PIXEL, movieHeight + GS_HALF_PIXEL, w, h);
    WriteTexturedRectangle(GS_HALF_PIXEL, GS_HALF_PIXEL, 0, 0,
                           movieWidth + GS_HALF_PIXEL, movieHeight / 2 + GS_HALF_PIXEL, w, half);
    func_0013FA48();
    func_0013F5E0();
    func_00140878();
    func_0013F648();
}
