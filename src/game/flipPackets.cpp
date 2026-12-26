#include "game/packet.h"
#include "game/dmaChannel.h"
#include "game/unknown.h"
#include "game/vid.h"

const unsigned int SETUP_PACKET_SIZE = 0x200;
const unsigned int KICK_PACKET_SIZE = 0x1400;
const unsigned int VIF_MARK_1234 = 0x07001234;
const unsigned int GS_CONTEXT_COUNT = 2;

// Start a packed GIF tag that ends the packet and sets a number of GS registers.
inline void WriteRegisterTag(unsigned int count) {
    unsigned int *tag = D_0032F168;
    tag[0] = count | (1 << GIF_EOP_SHIFT);
    tag[1] = GIF_ONE_REGISTER;
    tag[2] = GIF_ADDRESS_DATA;
    tag[3] = 0;
    D_0032F168 += 4;
}

inline void WritePacketWord(unsigned int word) {
    *D_0032F168 = word;
    D_0032F168++;
}

inline void WriteRegisterValue(PacketHalf *&p, PacketHalf value, unsigned int reg) {
    *p++ = value;
    *p++ = reg;
}

// The first entry that func_0013FE10 chains, or 0.
inline RenderEntry *FirstChainedEntry() {
    for (RenderLink *pos = D_002CBBB0.next; pos != &D_002CBBB0; pos = pos->next) {
        RenderEntry *entry = ((RenderNode *)pos)->entry;
        if (!(entry->Flag2() || (entry->flags & RENDER_UNCHAINED)
              || entry->context->start == entry->context->write)) {
            return entry;
        }
    }
    return 0;
}

// Send the chain of packets, called after a flip.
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
    WriteRegisterTag(14);
    PacketHalf *p = (PacketHalf *)D_0032F168;
    unsigned int width = D_002FDD58.width;
    unsigned int height = D_002FDD58.height;
    for (unsigned int i = 0; i < GS_CONTEXT_COUNT; i++) {
        WriteRegisterValue(p, D_0032F1AC | (PacketHalf)((width >> 6) & 0x3F) << 16
                              | (PacketHalf)D_0032F1A8 << 24, GS_FRAME_1 + i);
        WriteRegisterValue(p, D_0032F1A0 | (PacketHalf)D_0032F19C << 24, GS_ZBUF_1 + i);
        WriteRegisterValue(p, (PacketHalf)((0x800 - width / 2) << 4)
                              | (PacketHalf)((0x800 - height / 2) << 4) << 32, GS_XYOFFSET_1 + i);
        WriteRegisterValue(p, (PacketHalf)(width - 1) << 16 | (PacketHalf)(height - 1) << 48,
                           GS_SCISSOR_1 + i);
        WriteRegisterValue(p, 0x50000, GS_TEST_1 + i);
    }
    WriteRegisterValue(p, (PacketHalf)0x80 << 32 | 0x8080, GS_TEXA);
    WriteRegisterValue(p, 1, GS_PRMODECONT);
    WriteRegisterValue(p, 1, GS_COLCLAMP);
    WriteRegisterValue(p, 0, GS_DTHE);
    D_0032F168 = (unsigned int *)p;
    func_0013FA48();
    func_0013F5E0();
}

// Mark the end of the frame's drawing: a VIF mark and the GS's FINISH event.
extern "C" void func_00140878(void) {
    func_0013F540(DMA_CNT);
    WritePacketWord(VIF_MARK_1234);
    func_0013FA20();
    WriteRegisterTag(1);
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
    D_0029C7D0 = 1;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("Flip And Kick Lock");
    PopPacketContext();
}

extern "C" void func_00140AB8(void) {
    PushPacketContext(D_00331044);
    func_001431F8();
    D_0029C7D0 = 1;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("Black Screen Kick");
    PopPacketContext();
}

extern "C" void func_00140C28(void) {
    PushPacketContext(D_00331044);
    func_00143620();
    D_0029C7D0 = 1;
    func_0013F730(DMA_VIF1, 0);
    vid::WaitForDMAComplete("MPEG End Copy Kick");
    PopPacketContext();
}
