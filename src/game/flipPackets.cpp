#include "game/packet.h"
#include "game/dmaChannel.h"
#include "game/setting.h"
#include "game/unknown.h"
#include "game/vid.h"

const unsigned int SETUP_PACKET_SIZE = 0x200;
const unsigned int KICK_PACKET_SIZE = 0x1400;
const unsigned int VIF_MARK_1234 = 0x07001234;
const unsigned int GS_CONTEXT_COUNT = 2;
const unsigned int GS_COORD_CENTER = 0x800;
const unsigned int GS_Z_GEQUAL = 2;

// Bits set in mask are not written to the frame buffer.
inline PacketHalf GsFrame(unsigned int page, unsigned int width64, unsigned int format, unsigned int mask) {
    return page | (PacketHalf)width64 << 16 | (PacketHalf)format << 24 | (PacketHalf)mask << 32;
}

inline PacketHalf GsZbuf(unsigned int page, unsigned int format, unsigned int noWrite) {
    return page | (PacketHalf)format << 24 | (PacketHalf)noWrite << 32;
}

inline PacketHalf GsXYOffset(unsigned int x, unsigned int y) {
    return x | (PacketHalf)y << 32;
}

inline PacketHalf GsScissor(unsigned int maxX, unsigned int maxY) {
    return (PacketHalf)maxX << 16 | (PacketHalf)maxY << 48;
}

// Only the order shows the assert. TEST follows the tag pointer store in
// func_00140660 and the ZBUF pair in the display copies.
inline PacketHalf GsTest(unsigned int alphaTest, unsigned int alphaMethod, unsigned int reference,
                         unsigned int fail, unsigned int destTest, unsigned int destAlpha,
                         unsigned int depthTest, unsigned int depthMethod) {
    GAME_ASSERT();
    return alphaTest | (PacketHalf)alphaMethod << 1 | (PacketHalf)reference << 4 | (PacketHalf)fail << 12
        | (PacketHalf)destTest << 14 | (PacketHalf)destAlpha << 15
        | (PacketHalf)depthTest << 16 | (PacketHalf)depthMethod << 17;
}

inline void WritePacketWord(unsigned int word) {
    *D_0032F168 = word;
    D_0032F168++;
}

inline void WriteRegisterValue(PacketHalf *&p, PacketHalf value, unsigned int reg) {
    *p++ = value;
    *p++ = reg;
}

// The first entry in the chain built by func_0013FE10, or 0. The original keeps the
// entry and the result in one register and clears it after each skipped entry.
inline RenderEntry *FirstChainedEntry() {
    RenderLink *pos = &D_002CBBB0;
    RenderEntry *entry = 0;
    while (NextRenderLink(pos)) {
        entry = ((RenderNode *)pos)->entry;
        if (!(entry->Flag2() || (entry->flags & RENDER_UNCHAINED) || entry->context->Empty())) {
            break;
        }
        entry = 0;
    }
    return entry;
}

// Send the chain through VIF1, called after vid::Flip.
extern "C" void func_001403C8(void) {
    RenderEntry *entry = FirstChainedEntry();
    if (entry) {
        PushPacketContext(entry->context);
        func_0013F730(DMA_VIF1, 0);
        PopPacketContext();
    }
}

// Create the contexts of the packets below.
extern "C" void func_00140578(void) {
    D_0033103C = func_0013FB48(SETUP_PACKET_SIZE, 0, func_00140660, 0);
    D_00331040 = func_0013FB48(SETUP_PACKET_SIZE, 2, func_00140918, 0);
    Class_002BFD30 *context = new Class_002BFD30(KICK_PACKET_SIZE);
    D_00331044 = context;
}

// Set the frame and depth buffers, the drawing area and a few more registers for
// both GS contexts.
extern "C" void func_00140660(void) {
    func_0013F540(DMA_CNT);
    WritePacketWord(0);
    func_0013FA20();
    // Five registers per context and four shared by both.
    WriteGifTag(1, GIF_ADDRESS_DATA, 5 * GS_CONTEXT_COUNT + 4);

    unsigned int width = D_002FDD58.width;
    unsigned int height = D_002FDD58.height;
    unsigned int x = GS_COORD_CENTER - width / 2;
    unsigned int y = GS_COORD_CENTER - height / 2;
    PacketHalf frame = GsFrame(D_0032F1AC, (width >> 6) & GS_FRAME_WIDTH_MASK, D_0032F1A8, 0);
    PacketHalf zbuf = GsZbuf(D_0032F1A0, D_0032F19C, 0);
    PacketHalf offset = GsXYOffset(x << 4, y << 4);
    PacketHalf scissor = GsScissor(width - 1, height - 1);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    PacketHalf test = GsTest(0, 0, 0, 0, 0, 0, 1, GS_Z_GEQUAL);
    for (unsigned int i = 0; i < GS_CONTEXT_COUNT; i++) {
        WriteRegisterValue(p, frame, GS_FRAME_1 + i);
        WriteRegisterValue(p, zbuf, GS_ZBUF_1 + i);
        WriteRegisterValue(p, offset, GS_XYOFFSET_1 + i);
        WriteRegisterValue(p, scissor, GS_SCISSOR_1 + i);
        WriteRegisterValue(p, test, GS_TEST_1 + i);
    }
    WriteRegisterValue(p, GS_TEXA_BLACK_TRANSPARENT, GS_TEXA);
    WriteRegisterValue(p, 1, GS_PRMODECONT);
    WriteRegisterValue(p, 1, GS_COLCLAMP);
    WriteRegisterValue(p, 0, GS_DTHE);
    D_0032F168 = (unsigned int *)p;
    func_0013FA48();
    func_0013F5E0();
}

// Append a VIF mark and request a GS FINISH interrupt for the preceding drawing.
extern "C" void func_00140878(void) {
    func_0013F540(DMA_CNT);
    WritePacketWord(VIF_MARK_1234);
    func_0013FA20();
    WriteGifTag(1, GIF_ADDRESS_DATA, 1);
    unsigned int *p = D_0032F168;
    p[0] = 0x10001;
    p[1] = 0x10001;
    D_0032F168 = p + 4;
    p[2] = GS_FINISH;
    p[3] = 0;
    func_0013FA48();
    func_0013F5E0();
}

extern "C" void func_00140918(void) {
    func_0017E770();
    func_00140878();
    func_0013F648();
}

extern "C" void func_00140948(void) {
    PushPacketContext(D_00331044);
    func_00143008();
    D_0029C7D0 = GS_FINISH_PENDING;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("Flip And Kick Lock");
    PopPacketContext();
}

extern "C" void func_00140AB8(void) {
    PushPacketContext(D_00331044);
    func_001431F8();
    D_0029C7D0 = GS_FINISH_PENDING;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("Black Screen Kick");
    PopPacketContext();
}

extern "C" void func_00140C28(void) {
    PushPacketContext(D_00331044);
    func_00143620();
    D_0029C7D0 = GS_FINISH_PENDING;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("MPEG End Copy Kick");
    PopPacketContext();
}
