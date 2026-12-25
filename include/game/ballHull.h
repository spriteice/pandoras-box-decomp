#ifndef GAME_BALLHULL_H
#define GAME_BALLHULL_H

#include "game/serverContext.h"

const unsigned int BALL_HULL_TYPE = 0x11;
const unsigned int BALL_HULL_SERVER = 0x1B;

// The kind of shape a file holds. Slot 2 of the sibling class with the table at
// 0x2BDB90 returns 4, and func_0013AF60 tests for that value.
enum CollisionShapeType {
    SHAPE_002BDB90 = 4
};

// A file that has "BallHull" at 0x8. The offsets are relative to its start.
struct BallHullFile {
    char pad0[4];                   // 0x0
    CollisionShapeType shapeType;   // 0x4
    char name[8];                   // 0x8
    unsigned int size;              // 0x10  of the whole file
    unsigned int unk14;             // 0x14
    unsigned int unk18;             // 0x18
    FileRow unk1C;                  // 0x1C
    unsigned int unk2C;             // 0x2C
    unsigned int unk30;             // 0x30
    unsigned int unk34;             // 0x34
    unsigned int unk38;             // 0x38
    unsigned int offset3C;          // 0x3C
    unsigned int offset40;          // 0x40
    unsigned int offset44;          // 0x44
    unsigned int offset48;          // 0x48
    unsigned int offset4C;          // 0x4C
    unsigned int offset50;          // 0x50
    unsigned int offset54;          // 0x54
    unsigned int offset58;          // 0x58
    unsigned int offset5C;          // 0x5C
    unsigned int offset60;          // 0x60
    unsigned int offset64;          // 0x64

    char *At(unsigned int offset) {
        return (char *)this + offset;
    }
};

// A file that has "mCDbgHdr" at 0x4. It belongs to the last hull loaded.
struct BallHullDebug {
    char pad0[4];                   // 0x0
    char name[8];                   // 0x4
    unsigned int size;              // 0xC  of the whole file
};

// Slot 10 of Class_002BDF70 makes it from the file.
struct BallHullHeader : ItemRecord {
    unsigned int unk8;              // 0x8
    BallHullFile *hull;             // 0xC
    BallHullDebug *debug;           // 0x10

    BallHullHeader(const BallHullFile *file);
    void func_00138F78(const BallHullDebug *file);
};

// The base of two shapes. All three tables have 22 slots. Only the destructors
// are known.
struct Class_002BDD10 {
    LinkedItem *item;               // 0x0

    Class_002BDD10(LinkedItem *owner) : item(owner) {}
    virtual ~Class_002BDD10();
};

struct Class_002BDC50 : Class_002BDD10 {
    char pad8[8];                   // 0x8
    Vector unk10;                   // 0x10
    char pad20[0x10];               // 0x20
    unsigned int unk30;             // 0x30
    BallHullDebug *unk34;           // 0x34
    CollisionShapeType shapeType;   // 0x38
    unsigned int unk3C;             // 0x3C
    unsigned int unk40;             // 0x40
    unsigned int unk44;             // 0x44
    unsigned int unk48;             // 0x48
    char *unk4C;                    // 0x4C
    char *unk50;                    // 0x50
    char *unk54;                    // 0x54
    char *unk58;                    // 0x58
    char *unk5C;                    // 0x5C
    unsigned char *unk60;           // 0x60
    char *unk64;                    // 0x64
    char *unk68;                    // 0x68
    char *unk6C;                    // 0x6C
    char *unk70;                    // 0x70
    char *unk74;                    // 0x74
    unsigned int unk78;             // 0x78
    char pad7C[4];                  // 0x7C
    unsigned long unk80;            // 0x80
    Vector *unk88;                  // 0x88
    Vector *unk8C;                  // 0x8C
    unsigned int unk90;             // 0x90
    char pad94[0xC];                // 0x94

    Class_002BDC50(BallHullHeader *header, LinkedItem *owner);
    virtual ~Class_002BDC50();

    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
};

struct BallHullState {
    int unk0;                       // 0x0
    int unk4;                       // 0x4
    int unk8;                       // 0x8
    int unkC;                       // 0xC
    int unk10;                      // 0x10
    int unk14;                      // 0x14
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C
    int unk20;                      // 0x20
    int unk24;                      // 0x24

    void Reset() {
        unk0 = 0;
        unk4 = 0;
        unk8 = 0;
        unkC = 2;
        unk10 = 0;
        unk14 = 0;
        unk18 = 0;
        unk1C = 0;
        unk20 = 0;
        unk24 = 0;
    }
};

struct BallHullItem : HeaderItem {
    BallHullState state;            // 0x20
    Class_002BDD10 *shape;          // 0x48
    Class_002C0978 *server;         // 0x4C

    BallHullItem(ItemHeader *h) : HeaderItem(h), shape(0) {
        server = ServerOf(BALL_HULL_SERVER)->Slot18();
        state.Reset();
    }

    void *operator new(unsigned int size) {
        return AllocateAligned(size, 8);
    }
};

// The object that each hull gives its file's unk30 to.
extern void *D_0029BCF8;
extern "C" void func_0011EA98(void *object, unsigned int value);
extern "C" BallHullItem *func_00138E78(BallHullHeader *header);

#endif
