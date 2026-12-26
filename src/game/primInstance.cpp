#include "game/primInstance.h"

// The placement base uses only the item tag and header pointer on this path.
// PrimHeader has flags where ServerHeader would have a subcontext.
PrimInstance::PrimInstance(PrimHeader *h) : DrawInstance((ServerHeader *)h, &h->draw) {
    Quadword zero = ZeroVector();
    // Only the order shows this assert. The vector store precedes the byte initialisers.
    GAME_ASSERT();
    unkE0.q = zero;
    unk145 = -1;
    written = 0;
    drawn = 1;
    items = (PrimItem *)AllocateAligned(h->itemCount * sizeof(PrimItem), 8);
    packetSize = h->vertexSize * h->vertexCount * h->itemCount + PrimPacket::Size(h->itemCount + 1)
               + h->itemCount * 0x70 + 0x10;
    vertexQuadwords = streamPlaces[0] = streamPlaces[1] = streamPlaces[2] = streamPlaces[3] = 1;
    if (h->flags & PRIM_COLORS) {
        vertexQuadwords = streamPlaces[0] = 2;
    }
    if (h->flags & PRIM_STREAM2) {
        streamPlaces[0]++;
        streamPlaces[1]++;
        vertexQuadwords++;
    }
    if (h->flags & PRIM_TEXTURE_COORDS) {
        streamPlaces[0]++;
        streamPlaces[1]++;
        streamPlaces[2]++;
        vertexQuadwords++;
    }
    func_001410E8();
    if (h->flags & PRIM_REBUILT) {
        packets[0] = 0;
        packets[1] = 0;
    } else {
        packets[0] = func_001411B8();
        func_00141768(0);
        if (h->flags & PRIM_ONE_BUFFER) {
            packets[1] = packets[0];
            for (unsigned int i = 0; i < h->itemCount; i++) {
                // Only the order shows this assert. The loop reads itemCount again
                // after computing the index on each pass.
                GAME_ASSERT();
                items[i].start[1] = items[i].start[0];
            }
        } else {
            packets[1] = func_001411B8();
            func_00141768(1);
        }
    }
}

PrimInstance::~PrimInstance() {
    if (!(Header()->flags & PRIM_REBUILT)) {
        func_0013DB98(packets[0]);
        if (!(Header()->flags & PRIM_ONE_BUFFER)) {
            func_0013DB98(packets[1]);
        }
    }
    func_0013DB98(items);
}

void PrimInstance::func_00141030() {
    packets[0] = 0;
    packets[1] = 0;
    // Only the order shows this assert. Both pointers are cleared before reading drawn.
    GAME_ASSERT();
    int current = drawn;
    PrimPacket *packet = func_001411B8();
    int buffer = !current;
    packets[buffer] = packet;
    func_00141710(!drawn);
}

// Only the instruction order shows the assert. The context is fetched before
// the division finishes, its write pointer only after the size is in bytes.
inline void AdvancePacket(Class_002BFD30 *context, int quadwords) {
    GAME_ASSERT();
    context->start = context->write += quadwords * 4;
}

void PrimInstance::func_00141090() {
    int size = (char *)write - (char *)packets[drawn ? 0 : 1];
    AdvancePacket(D_00331048, (size + 15) / 16);
}

inline unsigned int VifCycle(unsigned int cycle) {
    return VIF_STCYCL | 1 << 8 | cycle;
}

inline unsigned int VifUnpack(unsigned int flags, unsigned int count, unsigned int address) {
    unsigned int code = address | VIF_UNPACK_V4_32;
    return code | flags | (count & VIF_NUM_MASK) << VIF_NUM_SHIFT;
}

void PrimInstance::func_001410E8() {
    PrimHeader *h = Header();
    streamCycle = VifCycle(vertexQuadwords);
    gifTag[0] = h->vertexCount | 1 << GIF_EOP_SHIFT;
    unsigned int options = vertexQuadwords | 0x4000;
    gifTag[1] = vertexQuadwords << 28 | h->primitive << 15 | options;
    gifTag[2] = h->registers;
    gifTag[3] = 0;
    unpackCodes[0] = VifUnpack(0x8000, h->vertexCount, streamPlaces[0]);
    unpackCodes[1] = VifUnpack(0xC000, h->vertexCount, streamPlaces[1]);
    unpackCodes[2] = VifUnpack(0x8000, h->vertexCount, streamPlaces[2]);
    unpackCodes[3] = VifUnpack(0x8000, h->vertexCount, streamPlaces[3]);
    plainCycle = VifCycle(1);
}

#ifdef NONMATCHING
// The compiler keeps the placement address in a different register and
// copies the result pointer later in both arms than the original does.
PrimPacket *PrimInstance::func_001411B8() {
    DrawBits bits(0, ~0);
    if (Header()->flags & PRIM_COLORS) {
        bits.set |= 0x10;
        bits.keep &= ~0x10;
    }
    unsigned int count = Header()->itemCount;
    PrimPacket *packet;
    if (Header()->flags & PRIM_REBUILT) {
        D_00331048->start = D_00331048->write;
        // Only the order shows this assert. The start pointer store precedes
        // both the copies of bits and the constants for the constructor.
        GAME_ASSERT();
        packet = new (D_00331048->start) PrimPacket(count + 1, bits);
    } else {
        packet = new (packetSize, 16) PrimPacket(count + 1, bits);
    }
    packet->unk8 = 0;
    packet->End()->code = 0;
    packet->count = 0;
    return packet;
}
#endif

unsigned int *PrimInstance::func_00141350(unsigned int *p, int stream, int item, int buffer) {
    while (((unsigned int)p & 0xF) != 0xC) {
        *p++ = 0;
    }
    *p++ = unpackCodes[stream] + vuAddress;
    PrimItem *entry = &items[item];
    entry->streamOffsets[stream] = p - entry->start[buffer];
    return p + Header()->vertexCount * 4;
}

inline void EndChain(DmaTag *tag) {
    tag->code = DMA_RET;
    tag->address = 0;
    tag->vif[0] = 0;
    tag->vif[1] = 0;
}

void PrimInstance::func_00141710(int buffer) {
    built = 0;
    vuAddress = 0;
    unsigned int count = Header()->itemCount;
    PrimPacket *packet = packets[buffer];
    EndChain(packet->tags);
    write = (unsigned int *)(((unsigned int)packet + PrimPacket::Size(count + 1) + 15) & ~15);
}

void PrimInstance::func_00141768(int buffer) {
    func_00141710(buffer);
    int count = Header()->itemCount;
    for (int i = 0; i < count; i++) {
        func_001413E8(i, buffer);
    }
}
