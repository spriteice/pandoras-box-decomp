#ifndef GAME_PRIMINSTANCE_H
#define GAME_PRIMINSTANCE_H

#include "game/camera.h"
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
const unsigned int PRIM_CULL_SPHERE = 0x10;
const unsigned int PRIM_REBUILT = 0x20;
const unsigned int PRIM_ONE_BUFFER = 0x40;

struct RenderTexture;
struct LightBlock;
struct Class_002BBCA8;

struct DrawPart {
    char pad0[0x38];               // 0x0
    RenderTexture *unk38;          // 0x38
    char pad3C[0x18];              // 0x3C
    unsigned int flags;            // 0x54
};

struct ModelExtra {
    char pad0[4];                  // 0x0
    unsigned short flags;          // 0x4
};

struct DrawModel {
    char pad0[0x3C];               // 0x0
    unsigned short sortKey;        // 0x3C
    unsigned short layer;          // 0x3E
    short partCount;               // 0x40
    char pad42[2];                 // 0x42
    ModelExtra *unk44;             // 0x44
    char pad48[0x18];              // 0x48
    DrawPart *parts[1];            // 0x60  partCount entries

    // Only the order in renEEPrimContext::Slot3 shows the assert. The count of
    // the list is stored before a single part is looked up.
    DrawPart *Part(int index) const {
        GAME_ASSERT();
        return parts[index];
    }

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

struct DrawPacket;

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

    DrawModel *Model(const DrawPacket *packet) const;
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

// The model that a packet draws. Only the order in renEEPrimContext::Slot3 shows
// the assert. The lights are stored before the packet's index is read.
inline DrawModel *DrawInstance::Model(const DrawPacket *packet) const {
    GAME_ASSERT();
    return draw->models[packet->unk8];
}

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
    Vector unkE0;                                // 0xE0  local sphere, radius in w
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
    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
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
    char pad0[0x360];              // 0x0
    ServerNodeHead cameras;        // 0x360
    char pad368[0x44];             // 0x368
    unsigned int drawMask;         // 0x3AC

    // A getter of its own keeps the null result on the empty list's path.
    static Camera *CameraAt(const RenderLink *node) {
        return static_cast<Camera *>(static_cast<const ServerItemNode *>(node)->item);
    }

    // The view draws through the first camera on its list.
    Camera *FirstCamera() const {
        const RenderLink *node = cameras.next;
        if (node == &cameras) {
            return 0;
        }
        return CameraAt(node);
    }
};

// The two matrices that an instance is drawn with.
struct RenderMatrices {
    Matrix unk0;                   // 0x0
    Matrix unk40;                  // 0x40

    // CopyMatrix makes the second copy read rows of the first one again.
    void Set(const Matrix &m) {
        unk40 = m;
        CopyMatrix(unk0, unk40);
    }
};

// What all linked parts of one instance share.
struct DrawNode {
    void **views;                  // 0x0   the view's two blocks
    LightBlock *lights;            // 0x4
    RenderMatrices *matrices;      // 0x8
    unsigned int unkC;             // 0xC
    DrawInstance *instance;        // 0x10

    // Only the order shows the assert. The instance is stored before the
    // matrices are.
    void SetMatrices(RenderMatrices *block, const Matrix &m) {
        GAME_ASSERT();
        matrices = block;
        block->Set(m);
    }
};

// One part in a render list.
struct DrawItem {
    DrawItem *next;                // 0x0
    DrawPacket *packet;            // 0x4
    DrawNode *node;                // 0x8
    DrawPart *part;                // 0xC
    float unk10;                   // 0x10
    unsigned char unk14;           // 0x14
    unsigned char unk15;           // 0x15
    unsigned char clip;            // 0x16
};

struct RenderBuckets {
    unsigned int count;            // 0x0   func_0023DC10 sets this to 1024
    DrawItem **buckets;            // 0x4
};

// The server at index 3 of the server table, as far as the drawables use it.
struct RenderServer3 : Class_002C0978 {
    RenderServer3(const ServerRecord *record);
    char pad24[0xB4];              // 0x24
    unsigned int extraCount;       // 0xD8
    ModelExtra *extras[1];         // 0xDC
};

const int RENDER_PASS_COUNT = 2;
const int RENDER_LAYER_COUNT = 2;
const int RENDER_LAYER_COUNTERS = 8;
const unsigned int DRAW_KEY_USE_LAYER = 0x8000;
const unsigned int DRAW_BUCKET_MASK = 0x7FFF;

// The class has its table at 002BD548. The two lists here are of two derived
// classes. func_0023DD00 clears eight counters per pass, but func_0023DC10
// allocates only two bucket arrays per pass.
struct RenderList : Class_002C0978 {
    RenderList(const ServerRecord *record);
    unsigned int counts[RENDER_PASS_COUNT][RENDER_LAYER_COUNTERS]; // 0x24
    RenderBuckets layers[RENDER_PASS_COUNT][RENDER_LAYER_COUNT];   // 0x64

    // Count for the model's own layer, then limit the layer to the bucket arrays.
    void CountParts(int pass, unsigned int &layer, int count) {
        counts[pass][layer] += count;
        if (layer >= RENDER_LAYER_COUNT) {
            layer = RENDER_LAYER_COUNT - 1;
        }
    }

    static unsigned int BucketLayer(unsigned int layer) {
        if (layer >= RENDER_LAYER_COUNT) {
            return RENDER_LAYER_COUNT - 1;
        }
        return layer;
    }

    // The same for one part. The copy in a variable is a guess the code needs.
    // Slot3 of renEEPrimContext differs in 3 words with CountParts here.
    void CountPart(int pass, unsigned int &layer) {
        unsigned int index = layer;
        counts[pass][index]++;
        index = BucketLayer(index);
        layer = index;
    }
};

extern int D_00331058;             // pass
extern char *D_0033105C;           // arena of the nodes and items
extern unsigned int D_00331060;    // bytes used in it
extern void *D_00331068[2];        // func_00152E28 fills it for each view
extern Class_002BBCA8 *D_0029C084;
extern RenderList *D_0029C2B8;
extern RenderList *D_0029C2BC;

// Pick the lights near a point and describe them in a block of the shared context.
extern "C" LightBlock *func_00152110(Class_002BBCA8 *lights, Vector *, Vector position, int);
extern "C" void func_00166BE8(RenderTexture *texture);
// Test a sphere against the view. The result is 0x80000000 outside. Otherwise it
// names the first planes found that the sphere crosses: 0x20 for the near plane, 2 and
// 8 for the two pairs of side planes, or 0 for none. The far plane is not reported.
extern "C" int func_00169120(DrawView *view, float x, float y, float z, float radius);

extern DrawView *D_0033104C;

// Shared render context. Rebuilt packets grow from write. ProcessServer also
// reserves space downwards from end.
extern Class_002BFD30 *D_00331048;

#endif
