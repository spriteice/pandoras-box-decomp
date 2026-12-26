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

// Begin a frame of the rebuilt kind with an empty packet for the buffer that is not
// drawn.
void PrimInstance::func_00141030() {
    packets[0] = 0;
    packets[1] = 0;
    // Only the order shows this assert. Both pointers are cleared before reading drawn.
    GAME_ASSERT();
    // The byte itself is kept over the call. With its opposite in the variable the
    // test comes before the call.
    int current = drawn;
    PrimPacket *packet = func_001411B8();
    int buffer = !current;
    packets[buffer] = packet;
    func_00141710(!drawn);
}

// Only the instruction order shows the assert. The write pointer is read only
// after the size is in bytes.
inline void AdvancePacket(Class_002BFD30 *context, int quadwords) {
    GAME_ASSERT();
    context->start = context->write += quadwords * 4;
}

// End that frame and take the space it used from the shared context.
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

// Prepare the VIF codes and the GIF tag that every item repeats.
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
// Make an empty packet, in the shared context if it is rebuilt in each frame.
// In the first arm the compiler swaps the registers of the context and the packet's
// address, and in both arms it copies the result at the end of the constructor,
// where the original copies it after the first one or two stores.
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

// Start one stream with its unpack code, so that the data begins on a quadword.
// Return the address after the data.
unsigned int *PrimInstance::func_00141350(unsigned int *p, int stream, int item, int buffer) {
    while (((unsigned int)p & 0xF) != 0xC) {
        *p++ = 0;
    }
    *p++ = unpackCodes[stream] + vuAddress;
    PrimItem *entry = &items[item];
    entry->streamOffsets[stream] = p - entry->start[buffer];
    return p + Header()->vertexCount * 4;
}

// Whether any part of the first model has bit 0 of its flags set.
inline int AnyPartFlag(const DrawHeader *draw) {
    int any = 0;
    const DrawModel *model = draw->models[0];
    for (int i = 0; i < model->PartCount(); i++) {
        if (model->parts[i]->flags & 1) {
            any = 1;
        }
    }
    return any;
}

// The next of the three addresses that items take in turn, relative to VIF1's
// TOPS register. The original still loads 0x2AB for a test that is gone, which
// shows a case of its own.
inline unsigned int NextVuAddress(unsigned int address) {
    switch (address) {
    case 0:
        return 0x155;
    case 0x155:
        return 0x2AB;
    case 0x2AB:
        return 0;
    default:
        return 0;
    }
}

// Build one item: its vertex streams, left empty for other code to fill, and the
// DMA tag that sends it. The tag after it returns to the calling chain until the
// next item is built, and starts one of three VU1 programs, chosen by the item's
// number.
void PrimInstance::func_001413E8(int index, int buffer) {
    packets[buffer]->count++;
    unsigned int *p = write;
    PrimItem *item = &items[index];
    item->start[buffer] = p;
    *p++ = streamCycle;
    *p++ = VifUnpack(0xC000, 1, vuAddress);
    item->tagOffset = p - item->start[buffer];
    *p++ = gifTag[0];
    *p++ = gifTag[1];
    *p++ = gifTag[2];
    *p++ = gifTag[3];
    if (Header()->flags & PRIM_POSITIONS) {
        p = func_00141350(p, 0, index, buffer);
    }
    if (Header()->flags & PRIM_STREAM2) {
        p = func_00141350(p, 2, index, buffer);
    }
    if (Header()->flags & PRIM_COLORS) {
        p = func_00141350(p, 1, index, buffer);
    }
    if (Header()->flags & PRIM_TEXTURE_COORDS) {
        *p++ = VIF_STMOD | AnyPartFlag(draw);
        p = func_00141350(p, 3, index, buffer);
        *p++ = VIF_STMOD;
    }
    *p++ = plainCycle;
    while (((unsigned int)p & 0xF) != ((unsigned int)item->start[buffer] & 0xF)) {
        *p++ = 0;
    }
    PrimPacket *packet = packets[buffer];
    packet->unk1A = packet->count % PRIM_SLOT_COUNT;
    DmaTag *tag = &packet->tags[index];
    tag->Ref(item->start[buffer], (int)p - (int)item->start[buffer] >> 4);
    DmaTag *end = tag + 1;
    end->code = DMA_RET;
    end->address = 0;
    end->vif[0] = VIF_MSCAL | (unsigned int)(index % PRIM_SLOT_COUNT * 0x18) >> 3;
    end->vif[1] = 0;
    unsigned int next = NextVuAddress(vuAddress);
    write = p;
    vuAddress = next;
    built++;
}

inline void EndChain(DmaTag *tag) {
    tag->code = DMA_RET;
    tag->address = 0;
    tag->vif[0] = 0;
    tag->vif[1] = 0;
}

// Start a buffer without items.
void PrimInstance::func_00141710(int buffer) {
    built = 0;
    vuAddress = 0;
    unsigned int count = Header()->itemCount;
    PrimPacket *packet = packets[buffer];
    EndChain(packet->tags);
    write = (unsigned int *)(((unsigned int)packet + PrimPacket::Size(count + 1) + 15) & ~15);
}

// Build all items of a buffer.
void PrimInstance::func_00141768(int buffer) {
    func_00141710(buffer);
    int count = Header()->itemCount;
    for (int i = 0; i < count; i++) {
        func_001413E8(i, buffer);
    }
}

// The address of one vertex in a stream of an item, for code that fills it in. An
// item that is not built yet must be the next one, because only that one is built.
Vector *PrimInstance::func_001417D8(int stream, int vertex, unsigned int item, int buffer) {
    // Only the order shows this assert. The buffer is stored after all the register
    // saves.
    GAME_ASSERT();
    written = buffer;
    if (item >= built) {
        // The padded target after the call shows this assert.
        GAME_ASSERT();
        func_001413E8(item, buffer);
    }
    PrimItem *entry = &items[item];
    return (Vector *)(entry->start[buffer] + entry->streamOffsets[stream]) + vertex;
}
