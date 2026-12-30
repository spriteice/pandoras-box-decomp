#ifndef GAME_BALLHULL_H
#define GAME_BALLHULL_H

#include "game/serverManager.h"

const unsigned int BALL_HULL_TYPE = 0x11;
const unsigned int BALL_HULL_SERVER = 0x1B;

// The kind of shape a file holds. Slot 2 of the sibling class with the table at
// 0x2BDB90 returns 4, and the hull's slot 9 tests for that value.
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

struct BallHullState;

const int BALL_HULL_HEAP_SIZE = 256;

// The direction bytes in the variable-sized surface record used for point depth.
struct BallHullSurface {
    char pad0[0x20];                // 0x0
    signed char unk20;              // 0x20  use the direction
    signed char unk21;              // 0x21  x
    signed char unk22;              // 0x22  y
    signed char unk23;              // 0x23  z
};

float func_0013A570(Quadword point, const BallHullSurface *surface,
                    const Vector *planes, int count);

// Ordered by the parameter of the first intersection with a part.
struct BallHullHit {
    float t;                        // 0x0
    unsigned short part;            // 0x4
    unsigned short element;         // 0x6
    unsigned short first;           // 0x8
};

// The heap reads t as an unaligned word. The local hit is word-aligned.
struct BallHullHeapEntry {
    BallHullHit hit __attribute__((packed)); // 0x0
};

extern int D_0032F400;
extern BallHullHeapEntry D_0032F408[BALL_HULL_HEAP_SIZE];

// A contact of a ball with the other shape, kept until slot 9's callback sees it.
// The members' written empty constructor gives it an implicit one, which stays
// out of line at 00241418.
struct HullShapeHit {
    float t;                        // 0x0
    FloatVector point;              // 0x10
    FloatVector normal;             // 0x20
    void *surface;                  // 0x30  the other shape's
    unsigned short part;            // 0x34
    unsigned short element;         // 0x36
};

// As in BallHullHeapEntry, only the heap reads t as an unaligned word.
struct HullShapeHeapEntry {
    HullShapeHit hit __attribute__((packed)); // 0x0
};

extern int D_00330008;
extern HullShapeHeapEntry D_002C7940[BALL_HULL_HEAP_SIZE];

// The base of two shapes. The methods that are empty here take what their
// overrides in the sibling class and the callers show. Slot 3 fills in a sphere
// with its radius in w and returns whether there is one. Slot 5 tests a segment,
// 6 a sphere, 7 a moving sphere with its radius in w, 8 a point and 9 another
// shape. Slots 5 to 8 return 0 for no hit, 1 for a hit or a callback's result
// of 12. Against shape 4 the hull's slot 9 counts hits whose callback does
// not return COLLISION_CONTINUE. Slot 10 counts the balls that a sphere hits.
struct Class_002BDD10 {
    LinkedItem *item;               // 0x0

    Class_002BDD10(LinkedItem *owner) : item(owner) {}
    virtual ~Class_002BDD10() {}
    virtual CollisionShapeType Slot2() = 0;
    virtual int Slot3(Vector *sphere) { return 0; }
    virtual int Slot4() { return 0; }
    virtual int Slot5(Vector start, Vector end) = 0;
    virtual int Slot6(Vector centre, float radius) = 0;
    virtual int Slot7(Vector sphere, Vector displacement) = 0;
    virtual int Slot8(Vector point) = 0;
    virtual int Slot9(Class_002BDD10 *other, BallHullState *state, BallHullState *otherState) = 0;
    virtual int Slot10(Vector centre, float radius) = 0;
    virtual void Slot11(Vector, float) {}
    virtual void Slot12() {}
    virtual void Slot13() {}
    virtual void Slot14() {}
    virtual int Slot15(Vector *, Vector *) { return 0; }
    virtual void Slot16(void *callback) {}
    virtual void Slot17() {}
    virtual void Slot18() {}
    virtual void Slot19() {}
    virtual void Slot20(unsigned int) {}
    virtual void Slot21(unsigned int) {}
    virtual void Slot22(Vector, unsigned int) {}

    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }

    void operator delete(void *p) {
        func_0013DB98(p);
    }
};

struct Class_002BDC50 : Class_002BDD10 {
    char pad8[8];                   // 0x8
    Vector unk10;                   // 0x10
    Vector bounds;                  // 0x20
    unsigned int unk30;             // 0x30  a matrix index
    BallHullDebug *unk34;           // 0x34
    CollisionShapeType shapeType;   // 0x38
    unsigned int unk3C;             // 0x3C  ball count
    unsigned int unk40;             // 0x40  part count
    unsigned int unk44;             // 0x44
    unsigned int unk48;             // 0x48
    char *unk4C;                    // 0x4C
    unsigned char *unk50;           // 0x50  matrix index of each ball
    unsigned char *unk54;           // 0x54
    unsigned char *unk58;           // 0x58
    Vector *unk5C;                  // 0x5C  local balls with radii in w
    unsigned char *unk60;           // 0x60  element count of each part
    unsigned char *unk64;           // 0x64  matrix index of each part
    unsigned char *unk68;           // 0x68
    char *unk6C;                    // 0x6C
    unsigned char *unk70;           // 0x70
    Vector *unk74;                  // 0x74  local spheres and planes, in part order
    unsigned int unk78;             // 0x78  1 for balls, 2 for parts, 3 for both
    char pad7C[4];                  // 0x7C
    unsigned long unk80;            // 0x80  last attachment serial
    Vector *unk88;                  // 0x88  world balls
    Vector *unk8C;                  // 0x8C  world spheres and planes
    unsigned int unk90;             // 0x90  frame of the last check in func_0013AED0
    char pad94[0xC];                // 0x94

    Class_002BDC50(BallHullHeader *header, LinkedItem *owner);
    virtual ~Class_002BDC50();
    void func_0013AA68();
    void func_0013AED0();
    virtual CollisionShapeType Slot2() { return shapeType; }
    virtual int Slot3(Vector *sphere);
    virtual int Slot4() { return unk30; }
    virtual int Slot5(Vector start, Vector end);
    virtual int Slot6(Vector centre, float radius);
    virtual int Slot7(Vector sphere, Vector displacement);
    virtual int Slot8(Vector point);
    virtual int Slot9(Class_002BDD10 *other, BallHullState *state, BallHullState *otherState);
    virtual int Slot10(Vector centre, float radius);
};

// One contact between two hulls. The second index can name a ball or a part.
struct HullPair {
    float t;                        // 0x0
    unsigned short ballA;           // 0x4
    unsigned short partB;           // 0x6
    unsigned short elementA;        // 0x8
    unsigned short elementB;        // 0xA
    char padC[2];                   // 0xC
    unsigned short firstB;          // 0xE  first element of the part
};

// As in the other two heaps, only the heap reads t as an unaligned word.
struct HullPairHeapEntry {
    HullPair hit __attribute__((packed)); // 0x0
};

extern int D_0033000C;
extern HullPairHeapEntry D_00330010[BALL_HULL_HEAP_SIZE];

// Hull pair tests, indexed by two bits per hull (1 for balls, 2 for parts).
// The first hull selects the row and the other selects the column.
// The ball test stops if either callback returns a value other than COLLISION_CONTINUE.
typedef int (*HullPairTest)(Class_002BDC50 *, Class_002BDC50 *, BallHullState *, BallHullState *);
extern HullPairTest D_0029BE70[16];

extern "C" int func_0013B048(Class_002BDC50 *hull, Class_002BDD10 *other,
                             BallHullState *state, BallHullState *otherState);
extern "C" int func_0013B538(Class_002BDC50 *hull, Class_002BDD10 *other,
                             BallHullState *state, BallHullState *otherState);

extern "C" int func_0013C3C0(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair);
extern "C" int func_0013C6A0(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair);
extern "C" int func_0013CA50(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair);
extern "C" int func_0013CFF0(Vector a, Vector b, Vector *point, Vector *direction);
extern "C" int func_0013D268(Vector a, Vector b, Vector c, Vector *point);
extern "C" int func_0013D328(Vector start, Vector displacement, Vector centre,
                             float radius, int report);
extern "C" int func_0013D458(Vector start, Vector displacement, Vector point, Vector axis,
                             float radius, int report);

// Called for each hit. A result of 12 ends the query. The report of a hull pair still
// calls the other hull's callback first.
typedef int (*CollisionCallback)(void);

struct BallHullState {
    int unk0;                       // 0x0  mask of items to test
    int unk4;                       // 0x4
    CollisionCallback unk8;         // 0x8
    int unkC;                       // 0xC
    int unk10;                      // 0x10
    int unk14;                      // 0x14
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C
    void *unk20;                    // 0x20  for the callback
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

struct SphereList;

const unsigned int COLLISION_LIST_COUNT = 4;
const unsigned int COLLISION_SOUND_LIST = 3;
// A bit of the query's unkC that asks a point test for the depth of the hit.
const int COLLISION_QUERY_DEPTH = 8;
// The bit of unkC that leaves the ball hulls out of a query.
const int COLLISION_QUERY_SKIP_HULLS = 4;
// What a callback returns to let the query go on.
const int COLLISION_CONTINUE = 11;
const int COLLISION_STOP = 12;

// The manager of the servers for collision shapes. Queries look in the selected
// list. That is the first one unless a caller has chosen another.
struct Class_002BDE90 : ServerManager {
    char pad30[0x100C];             // 0x30
    SphereList *lists[COLLISION_LIST_COUNT]; // 0x103C
    char pad104C[8];                // 0x104C
    SphereList *selectedList;       // 0x1054
    char pad1058[0x10];             // 0x1058
    unsigned int unk1068;           // 0x1068  the first nonzero unk30 of a hull's file
    char pad106C[8];                // 0x106C

    Class_002BDE90(const ServerRecord *record);
};

// The hit that a query's callback looks at.
struct CollisionHit {
    Vector unk0;                    // 0x0  hit point or ball centre in slot 10
    Vector unk10;                   // 0x10
    float depth;                    // 0x20  point depth, hit parameter, ball radius or 0
    ServerContext *owner;           // 0x24  the other item's owner in hull pair reports
    Class_002C0978 *server;         // 0x28  the item's wad. Slot 9 stores the other item's
    void *unk2C;                    // 0x2C  surface of the ball or part hit
    void *unk30;                    // 0x30  surface of the hull's own ball or part in slot 9
    unsigned short unk34;           // 0x34  matrix index of the ball or part hit
    unsigned short unk36;           // 0x36  matrix index of the hull's own ball or part
    unsigned int unk38;             // 0x38
};

extern Class_002BDE90 *D_0029BCF8;
// The offset in a surface record of the word that a query's unk4 is tested with.
extern unsigned int D_0029BCFC;
extern CollisionHit D_002C7790;
extern BallHullState D_0032F170;
// Test the point against the selected list.
extern "C" int func_0011E5E8(Class_002BDE90 *manager, Vector point);
extern "C" void func_0011EA98(Class_002BDE90 *manager, unsigned int value);
extern "C" BallHullItem *func_00138E78(BallHullHeader *header);

#endif
