#ifndef GAME_PRIMINSTANCE_H
#define GAME_PRIMINSTANCE_H

#include "game/packet.h"
#include "game/serverContext.h"

// These names are ours and describe only the structure of the objects.
const unsigned int PRIM_STREAM_COUNT = 4;
const int PRIM_BUFFER_COUNT = 2;
const int PRIM_SLOT_COUNT = 3;  // addresses that items take in turn, and VU1 programs

// Flags of a PrimHeader. The builders pair 1 with GIF register 5 (XYZ2),
// add register 1 (RGBAQ) for 2 and register 2 (ST) for 8.
const unsigned int PRIM_POSITIONS = 1;
const unsigned int PRIM_COLORS = 2;
const unsigned int PRIM_STREAM2 = 4;
const unsigned int PRIM_TEXTURE_COORDS = 8;
const unsigned int PRIM_REBUILT = 0x20;
const unsigned int PRIM_ONE_BUFFER = 0x40;

struct DrawPart {
    char pad0[0x54];               // 0x0
    unsigned int flags;            // 0x54
};

struct DrawModel {
    char pad0[0x40];               // 0x0
    short partCount;               // 0x40
    char pad42[0x1E];              // 0x42
    DrawPart *parts[1];            // 0x60  partCount entries

    // func_001413E8 matches only with a getter. It reads the count twice.
    int PartCount() const {
        return partCount;
    }
};

// The model array in the header. func_0023DEF0 appends to it.
// Only the count and data pointer are described here.
struct DrawHeader {
    unsigned int modelCount;       // 0x0
    DrawModel **models;            // 0x4
    char pad8[0x10];               // 0x8
};

// Five constructors call this base, including the one for PrimInstance.
struct DrawInstance : PlacedInstance {
    Vector unkB0;                  // 0xB0  four 1.0s
    unsigned long set;             // 0xC0
    unsigned long keep;            // 0xC8
    DrawHeader *draw;              // 0xD0
    unsigned int unkD4;            // 0xD4
    unsigned int drawMask;         // 0xD8  set by func_00150830

    DrawInstance(ServerHeader *header, DrawHeader *draw);
    ~DrawInstance() {}
};

struct PrimHeader : ItemHeader {
    void *unk4;                    // 0x4
    unsigned int flags;            // 0x8
    unsigned int registers;        // 0xC   of the GIF tag
    unsigned int primitive;        // 0x10
    DrawHeader draw;               // 0x14
    unsigned int vertexSize;       // 0x2C  bytes
    unsigned int vertexCount;      // 0x30  per item
    unsigned int itemCount;        // 0x34
};

// Bits to set and bits to keep.
struct DrawBits {
    unsigned int set;              // 0x0
    unsigned int keep;             // 0x4

    DrawBits(unsigned int set, unsigned int keep) : set(set), keep(keep) {}
};

struct DmaTag {
    unsigned int code;             // 0x0
    unsigned int address;          // 0x4
    unsigned int vif[2];           // 0x8

    void Ref(const void *data, int quadwords) {
        code = DMA_REF | quadwords;
        address = (unsigned int)data;
    }
};

// func_00158548 reads the low half of type. unk8 is the index of the model. For
// types 0xE, 0x1D and 0x24, func_00159B28 relocates the tag addresses in
// unk18 * unkC groups of count tags.
struct DrawPacket {
    unsigned int type;             // 0x0
    unsigned int count;            // 0x4
    unsigned short unk8;           // 0x8
    unsigned short unkA;           // 0xA
    unsigned int unkC;             // 0xC
    DrawBits bits;                 // 0x10
    unsigned char unk18;           // 0x18
    unsigned char unk19;           // 0x19
    unsigned short unk1A;          // 0x1A
    unsigned short unk1C;          // 0x1C
    unsigned short unk1E;          // 0x1E

    DrawPacket(unsigned int count, DrawBits bits, unsigned short a, unsigned int groups)
        : type(0xE), count(count), unkA(a), unkC(groups), bits(bits), unk18(1) {}
};

struct PrimPacket : DrawPacket {
    DmaTag tags[1];                // 0x20

    void *operator new(unsigned int, unsigned int *place) {
        return place;
    }

    void *operator new(unsigned int, unsigned int size, unsigned int align) {
        return AllocateAligned(size, align);
    }

    PrimPacket(unsigned int count, DrawBits bits) : DrawPacket(count, bits, 1, 1) {
        type = 0x1D;
        unk19 = 0;
        // A guess for func_001411B8. Without it the compiler shares the last three
        // stores between the two arms.
        GAME_ASSERT();
        unk1C = 0;
        unk1E = 0;
    }

    DmaTag *End() {
        return tags + unkC * count * unk18;
    }

    // The tags are followed by one more word.
    static unsigned int Size(unsigned int tagCount) {
        return sizeof(DrawPacket) + tagCount * sizeof(DmaTag) + sizeof(unsigned int);
    }
};

struct PrimItem {
    unsigned int *start[PRIM_BUFFER_COUNT];     // 0x0
    int tagOffset;                              // 0x8   in words
    int streamOffsets[PRIM_STREAM_COUNT];       // 0xC   in words
};

// Vertices that other code fills in, in packets this class builds.
struct PrimInstance : DrawInstance {
    Vector unkE0;                                // 0xE0
    PrimPacket *packets[PRIM_BUFFER_COUNT];      // 0xF0
    unsigned int streamCycle;                    // 0xF8
    unsigned int plainCycle;                     // 0xFC
    unsigned int gifTag[4];                      // 0x100
    unsigned int unpackCodes[PRIM_STREAM_COUNT]; // 0x110
    unsigned int vertexQuadwords;                // 0x120
    unsigned int streamPlaces[PRIM_STREAM_COUNT]; // 0x124
    unsigned int vuAddress;                      // 0x134  cycles through 0, 0x155, 0x2AB
    unsigned int packetSize;                     // 0x138
    unsigned int *write;                         // 0x13C
    PrimItem *items;                             // 0x140
    unsigned char built;                         // 0x144
    signed char unk145;                          // 0x145  part to draw, -1 for all
    // func_001417D8 sets written. renEEPrimContext::ProcessServer selects
    // that packet and copies its index to drawn, even if the packet is null.
    signed char written;                         // 0x146
    signed char drawn;                           // 0x147

    PrimInstance(PrimHeader *header);
    ~PrimInstance();
    void func_00141030();
    void func_00141090();
    void func_001410E8();
    PrimPacket *func_001411B8();
    unsigned int *func_00141350(unsigned int *p, int stream, int item, int buffer);
    void func_001413E8(int item, int buffer);
    void func_00141710(int buffer);
    void func_00141768(int buffer);
    Vector *func_001417D8(int stream, int vertex, unsigned int item, int buffer);

    PrimHeader *Header() const {
        return (PrimHeader *)header;
    }
};

// func_00152E28 selects each view in turn for the drawables' updates.
struct DrawView {
    char pad0[0x3AC];              // 0x0
    unsigned int drawMask;         // 0x3AC
};

extern DrawView *D_0033104C;

// Shared render context. Rebuilt packets grow from write. ProcessServer also
// reserves space downwards from end.
extern Class_002BFD30 *D_00331048;

#endif
