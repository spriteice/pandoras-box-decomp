#include "game/packet.h"

extern "C" void func_0013F8C8(PacketContext *context) {
    D_0032F168 = context->write;
    D_0033101C = context->start;
}

#ifdef NONMATCHING
// Emit a REF tag with ITOP and UNPACK. The compiler copies count instead
// of vuAddress, schedules the two halves differently and puts the quadword
// store in the return delay slot. The original leaves that slot empty.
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
    D_00331034 = D_0032F168;
    D_00331038 = ((code >> VIF_VN_SHIFT) & 3) + 1;
    *D_0032F168 = code | address | flags;
    D_0032F168++;
}

// Fill in NUM from the data following the VIF code. Only the
// instruction order shows the asserts around the division.
extern "C" void func_0013F9C8(void) {
    unsigned int bits = ((unsigned int)D_0032F168 - (unsigned int)D_00331034
                         - sizeof(unsigned int)) * 8;
    GAME_ASSERT();
    unsigned int count = bits / (D_00331038 * D_00331030);
    GAME_ASSERT();
    *D_00331034 |= (count & VIF_NUM_MASK) << VIF_NUM_SHIFT;
}

extern "C" void func_0013FA20(void) {
    D_00331034 = D_0032F168;
    *D_0032F168 = VIF_DIRECT;
    D_0032F168++;
}

// Count complete quadwords. The code itself drops out of the division.
extern "C" void func_0013FA48(void) {
    *D_00331034 |= ((unsigned int)D_0032F168 - (unsigned int)D_00331034) / sizeof(PacketQuad);
}

#ifdef NONMATCHING
// Fill in NLOOP, excluding the GIF tag itself. The compiler ORs the tag
// into the quotient and stores v0. The original ORs the quotient into
// the tag and stores v1.
extern "C" void func_0013FA78(void) {
    *D_00331014 = ((unsigned int)D_0032F168 - (unsigned int)D_00331014 - sizeof(PacketQuad))
                / D_00331010 | *D_00331014;
}
#endif

// Insert before the first entry with an equal or greater key.
extern "C" void func_0013FAB8(RenderEntry *entry) {
    RenderLink *pos = D_002CBBB0.next;
    while (pos != &D_002CBBB0) {
        if (((RenderNode *)pos)->entry->key >= entry->key) {
            break;
        }
        pos = pos->next;
    }
    RenderNode *node = (RenderNode *)func_0013DA10(D_002C7910);
    node->Init(entry);
    node->InsertBefore(pos);
}

#ifdef NONMATCHING
// Run callbacks first, then chain each nonempty packet to the next usable one.
// The compiler loads the callback and next packet after the state stores,
// leaving the callback delay slot empty. The original interleaves the loads
// with those stores and puts the advance at the bottom of the inner loop. The
// registers and scheduling around the NEXT tag differ as well.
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
        if (entry->Disabled() || (entry->flags & RENDER_SKIP_CHAIN) ||
            entry->context->start == entry->context->write) {
            pos = pos->next;
            continue;
        }

        PacketContext *first = entry->context;
        for (;;) {
            pos = pos->next;
            if (pos == &D_002CBBB0) {
                break;
            }
            RenderEntry *next = ((RenderNode *)pos)->entry;
            if (!next->Disabled() && !(next->flags & RENDER_SKIP_CHAIN) &&
                next->context->start != next->context->write) {
                break;
            }
        }
        if (pos != &D_002CBBB0) {
            PushPacketContext(first);
            unsigned int *address = ((RenderNode *)pos)->entry->context->start;
            unsigned int *p = AlignPacket(D_0032F168);
            *p++ = DMA_NEXT;
            *p++ = (unsigned int)address;
            D_0032F168 = p;
            PopPacketContext();
        }
    }
}
#endif

// Recheck the mode after the first swap. Mode 2 requests another swap.
extern "C" void func_001401A0(void) {
    for (RenderLink *pos = D_002CBBB0.next; pos != &D_002CBBB0; pos = pos->next) {
        RenderEntry *entry = ((RenderNode *)pos)->entry;
        if (entry->Disabled()) {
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
