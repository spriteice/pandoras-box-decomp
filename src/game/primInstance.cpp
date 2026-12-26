#include "game/primInstance.h"

inline void *operator new(unsigned int, unsigned int *place) {
    return place;
}

inline void *operator new(unsigned int, unsigned int size, unsigned int align) {
    return AllocateAligned(size, align);
}

PrimInstance::PrimInstance(PrimHeader *h) : DrawInstance((ServerHeader *)h, &h->draw) {
    unkE0.q = ZeroVector();
    drawn = 1;
    unk145 = -1;
    written = 0;
    streamPlaces[0] = streamPlaces[1] = streamPlaces[2] = streamPlaces[3] = vertexQuadwords = 1;
    items = (PrimItem *)AllocateAligned(h->itemCount * sizeof(PrimItem), 8);
    packetSize = h->vertexSize * h->vertexCount * h->itemCount + PrimPacket::Size(h->itemCount + 1)
               + h->itemCount * 0x70 + 0x10;
    if (h->flags & PRIM_COLORS) {
        vertexQuadwords = streamPlaces[0] = 2;
    }
    if (h->flags & PRIM_TEXTURE_COORDS) {
        streamPlaces[0]++;
        streamPlaces[1]++;
        vertexQuadwords++;
    }
    if (h->flags & PRIM_STREAM3) {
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
    packets[Filled()] = func_001411B8();
    func_00141710(Filled());
}

void PrimInstance::func_00141090() {
    int size = (char *)write - (char *)packets[Filled()];
    D_00331048->start = D_00331048->write += (size + 15) / 16 * 4;
}

inline unsigned int VifCycle(unsigned int cycle) {
    return VIF_STCYCL | 1 << 8 | cycle;
}

inline unsigned int VifUnpack(unsigned int flags, unsigned int count, unsigned int address) {
    return address | VIF_UNPACK_V4_32 | flags | (count & VIF_NUM_MASK) << VIF_NUM_SHIFT;
}

void PrimInstance::func_001410E8() {
    PrimHeader *h = Header();
    streamCycle = VifCycle(vertexQuadwords);
    gifTag[0] = h->vertexCount | 1 << GIF_EOP_SHIFT;
    gifTag[1] = vertexQuadwords << 28 | h->primitive << 15 | (vertexQuadwords | 0x4000);
    gifTag[2] = h->registers;
    gifTag[3] = 0;
    unpackCodes[0] = VifUnpack(0x8000, h->vertexCount, streamPlaces[0]);
    unpackCodes[1] = VifUnpack(0xC000, h->vertexCount, streamPlaces[1]);
    unpackCodes[2] = VifUnpack(0x8000, h->vertexCount, streamPlaces[2]);
    unpackCodes[3] = VifUnpack(0x8000, h->vertexCount, streamPlaces[3]);
    plainCycle = VifCycle(1);
}

PrimPacket *PrimInstance::func_001411B8() {
    DrawBits bits(0, ~0);
    if (Header()->flags & PRIM_COLORS) {
        bits.set |= 0x10;
        bits.keep &= ~0x10;
    }
    unsigned int count = Header()->itemCount;
    PrimPacket *packet;
    if (Header()->flags & PRIM_REBUILT) {
        GAME_ASSERT();
        D_00331048->start = D_00331048->write;
        packet = new (D_00331048->start) PrimPacket(count + 1, bits);
    } else {
        packet = new (packetSize, 16) PrimPacket(count + 1, bits);
    }
    packet->unk8 = 0;
    packet->tags[packet->count * packet->unkC * packet->unk18].code = 0;
    packet->count = 0;
    return packet;
}

unsigned int *PrimInstance::func_00141350(unsigned int *p, int stream, int item, int buffer) {
    while (((unsigned int)p & 0xF) != 0xC) {
        *p++ = 0;
    }
    *p++ = unpackCodes[stream] + vuAddress;
    PrimItem *entry = &items[item];
    entry->streamOffsets[stream] = p - entry->start[buffer];
    return p + Header()->vertexCount * 4;
}

inline int AnyPartFlag(const DrawHeader *draw) {
    int any = 0;
    const DrawModel *model = draw->models[0];
    for (int i = 0; i < model->partCount; i++) {
        if (model->parts[i]->flags & 1) {
            any = 1;
        }
    }
    return any;
}

inline unsigned int ProgramAddress(int item, int programs) {
    return (unsigned int)(item % programs * 0x18) >> 3;
}

// Three items at a time stay in VU1's memory.
inline unsigned int NextVuAddress(unsigned int address) {
    switch (address) {
    case 0:
        return 0x155;
    case 0x155:
        return 0x2AB;
    case 0x2AB:
    default:
        return 0;
    }
}

inline void EndChain(DmaTag *tag, unsigned int code) {
    tag->code = DMA_RET;
    tag->address = 0;
    tag->vif[0] = code;
    tag->vif[1] = 0;
}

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
    if (Header()->flags & PRIM_TEXTURE_COORDS) {
        p = func_00141350(p, 2, index, buffer);
    }
    if (Header()->flags & PRIM_COLORS) {
        p = func_00141350(p, 1, index, buffer);
    }
    if (Header()->flags & PRIM_STREAM3) {
        *p++ = VIF_STMOD | AnyPartFlag(draw);
        p = func_00141350(p, 3, index, buffer);
        *p++ = VIF_STMOD;
    }
    *p++ = plainCycle;
    while (((unsigned int)p & 0xF) != ((unsigned int)item->start[buffer] & 0xF)) {
        *p++ = 0;
    }
    PrimPacket *packet = packets[buffer];
    DmaTag *tag = &packet->tags[index];
    tag->Ref(item->start[buffer], (int)((char *)p - (char *)item->start[buffer]) >> 4);
    packet->unk1A = packet->count % 3;
    EndChain(tag + 1, VIF_MSCAL | ProgramAddress(index, 3));
    write = p;
    vuAddress = NextVuAddress(vuAddress);
    built++;
}

void PrimInstance::func_00141710(int buffer) {
    built = 0;
    vuAddress = 0;
    unsigned int count = Header()->itemCount;
    PrimPacket *packet = packets[buffer];
    EndChain(packet->tags, 0);
    write = (unsigned int *)(((unsigned int)packet + PrimPacket::Size(count + 1) + 15) & ~15);
}

void PrimInstance::func_00141768(int buffer) {
    func_00141710(buffer);
    int count = Header()->itemCount;
    for (int i = 0; i < count; i++) {
        func_001413E8(i, buffer);
    }
}
