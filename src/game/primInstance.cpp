#include "game/primInstance.h"

inline void *operator new(unsigned int, unsigned int *place) {
    return place;
}

inline void *operator new(unsigned int, unsigned int size, unsigned int align) {
    return AllocateAligned(size, align);
}

PrimInstance::PrimInstance(PrimHeader *h) : DrawInstance((InstanceHeader *)h, &h->draw) {
    unkE0.q = ZeroVector();
    drawn = 1;
    unk145 = -1;
    written = 0;
    PrimItem *array = (PrimItem *)AllocateAligned(h->itemCount * sizeof(PrimItem), 8);
    streamPlaces[0] = streamPlaces[1] = streamPlaces[2] = streamPlaces[3] = vertexQuadwords = 1;
    items = array;
    packetSize = h->vertexSize * h->vertexCount * h->itemCount + PrimPacket::Size(h->itemCount + 1)
               + h->itemCount * 0x70 + 0x10;
    if (h->flags & PRIM_COLORS) {
        streamPlaces[0]++;
        vertexQuadwords++;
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
        packets[0] = packets[1] = 0;
    } else {
        packets[0] = func_001411B8();
        func_00141768(0);
        if (h->flags & PRIM_ONE_BUFFER) {
            packets[1] = packets[0];
            for (unsigned int i = 0; i < Header()->itemCount; i++) {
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
    int buffer = drawn == 0;
    packets[buffer] = func_001411B8();
    func_00141710(buffer);
}

void PrimInstance::func_00141090() {
    int size = (char *)write - (char *)packets[drawn == 0];
    D_00331048->start += (size + 15) / 16 * 4;
    D_00331048->write = D_00331048->start;
}

inline unsigned int VifCycle(unsigned int cycle) {
    return VIF_STCYCL | 1 << 8 | cycle;
}

inline unsigned int VifUnpack(unsigned int flags, unsigned int count, unsigned int address) {
    return VIF_UNPACK_V4_32 | flags | (count & VIF_NUM_MASK) << VIF_NUM_SHIFT | address;
}

void PrimInstance::func_001410E8() {
    PrimHeader *h = Header();
    streamCycle = VifCycle(vertexQuadwords);
    gifTag[0] = h->vertexCount | 1 << GIF_EOP_SHIFT;
    gifTag[1] = vertexQuadwords << 28 | h->primitive << 15 | 0x4000;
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
    PrimPacket *packet;
    if (Header()->flags & PRIM_REBUILT) {
        GAME_ASSERT();
        D_00331048->start = D_00331048->write;
        packet = new (D_00331048->start) PrimPacket(Header()->itemCount + 1, bits);
    } else {
        packet = new (packetSize, 16) PrimPacket(Header()->itemCount + 1, bits);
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
    items[item].streamOffsets[stream] = p - items[item].start[buffer];
    return p + Header()->vertexCount * 4;
}

inline int AnyPartFlag(const DrawModel *model) {
    int any = 0;
    for (int i = 0; i < model->partCount; i++) {
        if (model->parts[i]->flags & 1) {
            any = 1;
        }
    }
    return any;
}

inline int ProgramAddress(int item, int programs) {
    return item % programs * 0x18 >> 3;
}

inline void EndChain(DmaTag *tag) {
    tag->code = DMA_RET;
    tag->address = 0;
    tag->vif[0] = 0;
    tag->vif[1] = 0;
}

void PrimInstance::func_001413E8(int index, int buffer) {
    PrimPacket *packet = packets[buffer];
    packet->count++;
    unsigned int *p = write;
    PrimItem *item = &items[index];
    item->start[buffer] = p;
    *p++ = streamCycle;
    *p++ = vuAddress | 0xC000 | VIF_UNPACK_V4_32 | 1 << VIF_NUM_SHIFT;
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
        *p++ = VIF_STMOD | AnyPartFlag(source->models[0]);
        p = func_00141350(p, 3, index, buffer);
        *p++ = VIF_STMOD;
    }
    *p++ = plainCycle;
    while (((unsigned int)p & 0xF) != ((unsigned int)item->start[buffer] & 0xF)) {
        *p++ = 0;
    }
    DmaTag *tag = &packet->tags[index];
    tag->Ref(item->start[buffer], (int)((char *)p - (char *)item->start[buffer]) >> 4);
    EndChain(tag + 1);
    packet->unk1A = packet->count % 3;
    tag[1].vif[0] = VIF_MSCAL | ProgramAddress(index, 3);
    switch (vuAddress) {
    case 0:
        vuAddress = 0x155;
        break;
    case 0x155:
        vuAddress = 0x2AB;
        break;
    default:
        vuAddress = 0;
        break;
    }
    write = p;
    built++;
}

void PrimInstance::func_00141710(int buffer) {
    built = 0;
    vuAddress = 0;
    PrimPacket *packet = packets[buffer];
    EndChain(packet->tags);
    write = (unsigned int *)(((unsigned int)packet + PrimPacket::Size(Header()->itemCount + 1) + 15) & ~15);
}

void PrimInstance::func_00141768(int buffer) {
    func_00141710(buffer);
    int count = Header()->itemCount;
    for (int i = 0; i < count; i++) {
        func_001413E8(i, buffer);
    }
}
