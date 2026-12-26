#ifndef GAME_PRIMINSTANCE_H
#define GAME_PRIMINSTANCE_H

#include "game/packet.h"
#include "game/serverContext.h"

const unsigned int PRIM_STREAM_COUNT = 4;
const int PRIM_BUFFER_COUNT = 2;

// Flags of a PrimHeader.
const unsigned int PRIM_POSITIONS = 1;
const unsigned int PRIM_COLORS = 2;
const unsigned int PRIM_TEXTURE_COORDS = 4;
const unsigned int PRIM_STREAM3 = 8;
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
};

// The part of a header that describes what an instance draws.
struct DrawHeader {
    void *unk0;                    // 0x0
    DrawModel **models;            // 0x4
    char pad8[0x10];               // 0x8
};

// A placed instance that is drawn. Five classes call its constructor.
struct DrawInstance : PlacedInstance {
    float unkB0[4];                // 0xB0  1.0 each
    unsigned long unkC0;           // 0xC0
    unsigned long unkC8;           // 0xC8
    DrawHeader *draw;              // 0xD0
    unsigned int unkD4;            // 0xD4
    unsigned int unkD8;            // 0xD8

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
        address = (unsigned int)data;
        code = DMA_REF | quadwords;
    }
};

// A header in front of a chain of DMA tags. func_00158548 and func_00159B28 read
// the types 0xE, 0x1D and 0x24.
struct DrawPacket {
    int type;                      // 0x0
    unsigned int count;            // 0x4
    short unk8;                    // 0x8
    short unkA;                    // 0xA
    int unkC;                      // 0xC
    DrawBits bits;                 // 0x10
    unsigned char unk18;           // 0x18
    unsigned char unk19;           // 0x19
    short unk1A;                   // 0x1A
    short unk1C;                   // 0x1C
    short unk1E;                   // 0x1E

    DrawPacket(unsigned int count, DrawBits bits)
        : type(0xE), count(count), unkA(1), unkC(1), bits(bits), unk18(1) {}
};

struct PrimPacket : DrawPacket {
    DmaTag tags[1];                // 0x20

    PrimPacket(unsigned int count, DrawBits bits) : DrawPacket(count, bits) {
        type = 0x1D;
        unk19 = 0;
        unk1C = 0;
        unk1E = 0;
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
    unsigned int streamPlaces[PRIM_STREAM_COUNT];// 0x124
    unsigned int vuAddress;                           // 0x134
    unsigned int packetSize;                     // 0x138
    unsigned int *write;                         // 0x13C
    PrimItem *items;                             // 0x140
    unsigned char built;                         // 0x144
    signed char unk145;                          // 0x145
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

    // The buffer to fill while the other one is drawn.
    int Filled() const {
        return drawn == 0;
    }

    PrimHeader *Header() const {
        return (PrimHeader *)header;
    }
};

extern Class_002BFD30 *D_00331048;  // the packet of the instances rebuilt in each frame

#endif
