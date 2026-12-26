#include "game/packet.h"
#include "game/dmaChannel.h"
#include "game/libkernl.h"

// Start a packed GIF tag with one register per loop. Save its address and
// the loop size for func_0013FA78.
inline void OpenGifTag(int eop, unsigned int reg, unsigned int size) {
    unsigned int *tag = D_0032F168;
    D_00331014 = (unsigned int)tag;
    D_00331010 = size;
    tag[0] = eop << GIF_EOP_SHIFT;
    tag[1] = GIF_ONE_REGISTER;
    tag[2] = reg;
    tag[3] = 0;
    D_0032F168 += 4;
}

// Cache one pending value and append it as a pair of data and address.
inline void WriteRegister(PacketState *state, PacketHalf *&p, int reg) {
    PacketHalf value = state->pending[reg];
    state->current[reg] = value;
    p[0] = value;
    p[1] = reg;
    p += 2;
}

inline void UpdateRegister(PacketState *state, PacketHalf *&p, int reg) {
    if (state->current[reg] != state->pending[reg]) {
        WriteRegister(state, p, reg);
    }
}

#ifdef NONMATCHING
// Send RGBAQ and the marked registers whose pending values differ from the
// cache. The compiler loads the masks after writing the GIF tag. The original
// loads them before it. The tag stores and the advance past RGBAQ also move.
extern "C" void func_0013EFF0(PacketState *state, int eop) {
    func_0013F540(DMA_CNT);
    *D_0032F168 = 0;
    D_0032F168++;
    func_0013FA20();
    PacketHalf low = state->masks[0];
    PacketHalf high = state->masks[1];
    OpenGifTag(eop, GIF_ADDRESS_DATA, sizeof(PacketQuad));
    PacketHalf *p = (PacketHalf *)D_0032F168;
    WriteRegister(state, p, GS_RGBAQ);
    if (low & ((PacketHalf)1 << GS_TEX0_1)) {
        UpdateRegister(state, p, GS_TEX0_1);
    }
    if (low & ((PacketHalf)1 << GS_TEX0_2)) {
        UpdateRegister(state, p, GS_TEX0_2);
    }
    if (low & ((PacketHalf)1 << GS_CLAMP_1)) {
        UpdateRegister(state, p, GS_CLAMP_1);
    }
    if (low & ((PacketHalf)1 << GS_CLAMP_2)) {
        UpdateRegister(state, p, GS_CLAMP_2);
    }
    if (low & ((PacketHalf)1 << GS_TEX1_1)) {
        UpdateRegister(state, p, GS_TEX1_1);
    }
    if (low & ((PacketHalf)1 << GS_TEX1_2)) {
        UpdateRegister(state, p, GS_TEX1_2);
    }
    if (low & ((PacketHalf)1 << GS_XYOFFSET_1)) {
        UpdateRegister(state, p, GS_XYOFFSET_1);
    }
    if (low & ((PacketHalf)1 << GS_XYOFFSET_2)) {
        UpdateRegister(state, p, GS_XYOFFSET_2);
    }
    if (low & ((PacketHalf)1 << GS_PRMODECONT)) {
        UpdateRegister(state, p, GS_PRMODECONT);
    }
    if (low & ((PacketHalf)1 << GS_TEXA)) {
        UpdateRegister(state, p, GS_TEXA);
    }
    if (high & ((PacketHalf)1 << (GS_SCISSOR_1 - 64))) {
        UpdateRegister(state, p, GS_SCISSOR_1);
    }
    if (high & ((PacketHalf)1 << (GS_SCISSOR_2 - 64))) {
        UpdateRegister(state, p, GS_SCISSOR_2);
    }
    if (high & ((PacketHalf)1 << (GS_ALPHA_1 - 64))) {
        UpdateRegister(state, p, GS_ALPHA_1);
    }
    if (high & ((PacketHalf)1 << (GS_ALPHA_2 - 64))) {
        UpdateRegister(state, p, GS_ALPHA_2);
    }
    if (high & ((PacketHalf)1 << (GS_DIMX - 64))) {
        UpdateRegister(state, p, GS_DIMX);
    }
    if (high & ((PacketHalf)1 << (GS_DTHE - 64))) {
        UpdateRegister(state, p, GS_DTHE);
    }
    if (high & ((PacketHalf)1 << (GS_COLCLAMP - 64))) {
        UpdateRegister(state, p, GS_COLCLAMP);
    }
    if (high & ((PacketHalf)1 << (GS_TEST_1 - 64))) {
        UpdateRegister(state, p, GS_TEST_1);
    }
    if (high & ((PacketHalf)1 << (GS_TEST_2 - 64))) {
        UpdateRegister(state, p, GS_TEST_2);
    }
    if (high & ((PacketHalf)1 << (GS_FRAME_1 - 64))) {
        UpdateRegister(state, p, GS_FRAME_1);
    }
    if (high & ((PacketHalf)1 << (GS_FRAME_2 - 64))) {
        UpdateRegister(state, p, GS_FRAME_2);
    }
    if (high & ((PacketHalf)1 << (GS_ZBUF_1 - 64))) {
        UpdateRegister(state, p, GS_ZBUF_1);
    }
    if (high & ((PacketHalf)1 << (GS_ZBUF_2 - 64))) {
        UpdateRegister(state, p, GS_ZBUF_2);
    }
    D_0032F168 = (unsigned int *)p;
    func_0013FA78();
    func_0013FA48();
    func_0013F5E0();
    state->masks[0] = state->masks[1] = 0;
}
#endif

extern "C" void func_0013F4E0(int eop) {
    PacketState *state = D_002CBB98.Top();
    if (state->Changed()) {
        func_0013EFF0(state, eop);
    }
}

// Open a DMA tag. func_0013F5E0 fills in its length.
extern "C" void func_0013F540(unsigned int code) {
    unsigned int *p = AlignPacket(D_0032F168);
    D_00331018 = p;
    D_0032F168 = p + 2;
    p[0] = code;
    p[1] = 0;
}

// The same with an address.
extern "C" void func_0013F590(unsigned int code, unsigned int address) {
    unsigned int *p = AlignPacket(D_0032F168);
    D_00331018 = p;
    D_0032F168 = p + 2;
    p[0] = code;
    p[1] = address;
}

// Fill in the number of quadwords after the open tag and return the packet's size
// so far in bytes.
extern "C" unsigned int func_0013F5E0(void) {
    unsigned int *p = AlignPacket(D_0032F168);
    D_0032F168 = p;
    *D_00331018 |= ((unsigned int)p - (unsigned int)D_00331018 - sizeof(PacketQuad)) / sizeof(PacketQuad);
    return (unsigned int)p - (unsigned int)D_0033101C;
}

// Write an end tag and return the packet's size in bytes.
extern "C" unsigned int func_0013F648(void) {
    unsigned int *p = AlignPacket(D_0032F168);
    *p++ = DMA_END;
    *p++ = 0;
    *p++ = 0;
    *p++ = 0;
    D_0032F168 = p;
    return (unsigned int)D_0032F168 - (unsigned int)D_0033101C;
}

extern "C" void func_0013F6B8(void) {
    sceDmaReset(1);
    D_00331020 = sceDmaGetChan(DMA_VIF1);
    D_00331024 = sceDmaGetChan(DMA_GIF);
    D_00331028 = sceDmaGetChan(DMA_FROM_SPR);
    D_0033102C = sceDmaGetChan(DMA_TO_SPR);
    D_00331020->control |= DMA_TRANSFER_TAG;
}

// Send the current packet to VIF1 (channel 1) or the GIF (channel 2).
// Only the order shows the assert. Both saves precede loading the constant
// for the interrupt test.
extern "C" void func_0013F730(int channel, int interrupt) {
    GAME_ASSERT();
    if (interrupt == 1) {
        iFlushCache(0);
    } else {
        FlushCache(0);
    }
    switch (channel) {
    case DMA_VIF0:
        break;
    case DMA_VIF1:
        sceDmaSend(D_00331020, D_0033101C);
        break;
    case DMA_GIF:
        sceDmaSend(D_00331024, D_0033101C);
        break;
    }
}

// Count the words used at both ends of the half in use, then start on the
// other half. Only the order shows the asserts. The buffer is read before
// the half selector, and end is stored before computing the new selector.
void Class_002BFD10::SwapBuffers() {
    unsigned int *base = buffer;
    GAME_ASSERT();
    int first = firstHalf;
    used = (write - (first ? base : base + halfSize))
         + ((first ? base + halfSize : base + halfSize * 2) - end);
    if (used > mostUsed) {
        mostUsed = used;
    }
    start = write = OtherHalfStart(this);
    end = start + halfSize;
    GAME_ASSERT();
    firstHalf = 1 - firstHalf;
    state.Invalidate();
}

extern "C" void func_0013F8A0(void) {
    D_0032ED60 = CONTEXT_STACK_CAPACITY;
    func_0013F6B8();
}

extern "C" void func_0013F8C8(Class_002BFD30 *context) {
    D_0032F168 = context->write;
    D_0033101C = context->start;
}

#ifdef NONMATCHING
// Emit a REF tag with ITOP and UNPACK. The compiler copies count instead of
// vuAddress to another register, orders the start and the two halves
// differently, and uses other registers for the parts of the halves and for
// the quadword. It puts the quadword store in the return delay slot, which the
// original leaves empty.
extern "C" void func_0013F8E8(unsigned int address, int count, int vuAddress, int offset) {
    unsigned int *p = AlignPacket(D_0032F168);
    PacketHalf dma = (DMA_REF | count) | ((PacketHalf)address << 32);
    int unpack = (vuAddress + offset) | (count << VIF_NUM_SHIFT) | VIF_UNPACK_V4_32;
    PacketHalf vif = (VIF_ITOP | vuAddress) | ((PacketHalf)unpack << 32);
    PacketQuad tag = PackTag(dma, vif);
    D_0032F168 = p + sizeof(PacketQuad) / sizeof(*p);
    *(PacketQuad *)p = tag;
}
#endif

// Open an UNPACK and remember the size of one vector.
extern "C" void func_0013F970(unsigned int address, unsigned int code, unsigned int flags) {
    D_00331030 = 32 >> ((code >> VIF_VL_SHIFT) & 3);
    D_00331034 = (unsigned int)D_0032F168;
    D_00331038 = ((code >> VIF_VN_SHIFT) & 3) + 1;
    *D_0032F168 = code | address | flags;
    D_0032F168++;
}

// Fill in NUM from the data following the VIF code. Only the instruction
// order and one register show the asserts around the division.
extern "C" void func_0013F9C8(void) {
    unsigned int bits = ((unsigned int)D_0032F168 - D_00331034
                         - sizeof(unsigned int)) * 8;
    GAME_ASSERT();
    unsigned int count = bits / (D_00331038 * D_00331030);
    GAME_ASSERT();
    *(unsigned int *)D_00331034 |= (count & VIF_NUM_MASK) << VIF_NUM_SHIFT;
}

extern "C" void func_0013FA20(void) {
    D_00331034 = (unsigned int)D_0032F168;
    *D_0032F168 = VIF_DIRECT;
    D_0032F168++;
}

// Count complete quadwords. The code itself drops out of the division.
extern "C" void func_0013FA48(void) {
    *(unsigned int *)D_00331034 |= ((unsigned int)D_0032F168 - D_00331034) / sizeof(PacketQuad);
}

// Fill in NLOOP, excluding the GIF tag itself, and return it. Two callers,
// func_00154830 and func_00154C08, store the result.
extern "C" unsigned int func_0013FA78(void) {
    unsigned int count = ((unsigned int)D_0032F168 - D_00331014 - sizeof(PacketQuad))
                         / D_00331010;
    *(unsigned int *)D_00331014 |= count;
    return count;
}

// Insert before the first entry with an equal or greater key.
extern "C" void func_0013FAB8(RenderEntry *entry) {
    RenderLink *pos = D_002CBBB0.next;
    while (pos != &D_002CBBB0) {
        if (((RenderNode *)pos)->entry->key >= entry->key) {
            break;
        }
        pos = pos->next;
    }
    RenderNode *node = (RenderNode *)func_0013DA10(D_002C7910.pool);
    node->Init(entry);
    node->InsertBefore(pos);
}

extern "C" Class_002BFD30 *func_0013FB48(unsigned int size, unsigned int key, RenderCallback callback, int flags) {
    Class_002BFD30 *context = new Class_002BFD10(size);
    func_0013FAB8(new RenderEntry(context, key, callback, flags));
    return context;
}

extern "C" Class_002BFD30 *func_0013FCA8(unsigned int size, unsigned int key, RenderCallback callback, int flags) {
    Class_002BFD30 *context = new Class_002BFCF0(size);
    func_0013FAB8(new RenderEntry(context, key, callback, flags));
    return context;
}

// Step to the next entry, or return false at the list's head. The search in
// func_0013FE10 suggests an inline function. It has the step and the end test at
// the bottom. With both written in the loop, the compiler puts them at the top.
inline bool NextRenderLink(RenderLink *&pos) {
    pos = pos->next;
    if (pos == &D_002CBBB0) {
        return false;
    }
    return true;
}

// Only the order in func_0013FE10 shows the assert. Both tag words and
// the new write pointer are stored before the pop starts aligning it.
inline void WriteDmaTag(unsigned int code, unsigned int address) {
    unsigned int *p = AlignPacket(D_0032F168);
    *p++ = code;
    *p++ = address;
    D_0032F168 = p;
    GAME_ASSERT();
}

// Run the callbacks, each in its own context. Then end each packet with a jump to
// the next one, except the last. Empty packets and entries with either flag are
// left out.
extern "C" void func_0013FE10(void) {
    RenderLink *pos;
    for (pos = D_002CBBB0.next; pos != &D_002CBBB0; pos = pos->next) {
        RenderEntry *entry = ((RenderNode *)pos)->entry;
        if (entry->callback) {
            PushPacketContext(entry->context);
            entry->callback();
            PopPacketContext();
        }
    }

    pos = D_002CBBB0.next;
    while (pos != &D_002CBBB0) {
        RenderEntry *entry = ((RenderNode *)pos)->entry;
        if (entry->Flag2() || (entry->flags & RENDER_UNCHAINED)
            || entry->context->start == entry->context->write) {
            pos = pos->next;
            continue;
        }
        while (NextRenderLink(pos)) {
            RenderEntry *next = ((RenderNode *)pos)->entry;
            if (!(next->Flag2() || (next->flags & RENDER_UNCHAINED)
                  || next->context->start == next->context->write)) {
                break;
            }
        }
        if (pos != &D_002CBBB0) {
            PushPacketContext(entry->context);
            WriteDmaTag(DMA_NEXT, (unsigned int)((RenderNode *)pos)->entry->context->start);
            PopPacketContext();
        }
    }
}

// Recheck the mode after the first swap. Mode 2 requests another swap.
extern "C" void func_001401A0(void) {
    for (RenderLink *pos = D_002CBBB0.next; pos != &D_002CBBB0; pos = pos->next) {
        RenderEntry *entry = ((RenderNode *)pos)->entry;
        if (entry->Flag2()) {
            continue;
        }
        PushPacketContext(entry->context);
        if (D_0029C7CC) {
            SwapPacketBuffers();
        }
        if (D_0029C7CC == 2) {
            SwapPacketBuffers();
        }
        PopPacketContext();
    }
}
