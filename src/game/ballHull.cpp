#include "game/ballHull.h"

// Copy the file. The debug data comes in a file of its own.
BallHullHeader::BallHullHeader(const BallHullFile *file) {
    tag = BALL_HULL_TYPE;
    unk8 = 0;
    headers = 0;
    func_0011EA98(D_0029BCF8, file->unk30);
    hull = (BallHullFile *)AllocateAligned(file->size, sizeof(Vector));
    memcpy(hull, file, file->size);
    debug = 0;
}

// Make an item from a header, with the shape that its file describes.
extern "C" BallHullItem *func_00138E78(BallHullHeader *header) {
    BallHullItem *item = new BallHullItem(header);
    item->shape = new Class_002BDC50(header, item);
    return item;
}

// Copy the debug data for the hull.
void BallHullHeader::func_00138F78(const BallHullDebug *file) {
    debug = (BallHullDebug *)AllocateAligned(file->size, sizeof(Vector));
    memcpy(debug, file, file->size);
}

// Turn the file's offsets into pointers and allocate the working arrays.
Class_002BDC50::Class_002BDC50(BallHullHeader *header, LinkedItem *owner) : Class_002BDD10(owner) {
    GAME_ASSERT();
    BallHullFile *file = header->hull;
    unk30 = file->unk2C;
    unk3C = file->unk14;
    unk40 = file->unk18;
    Vector v;
    PackFloats(v.q, file->unk1C.x, file->unk1C.y, file->unk1C.z, file->unk1C.w);
    unk10.q = v.q;
    unk34 = header->debug;
    shapeType = file->shapeType;
    unk44 = file->unk34;
    unk48 = file->unk38;
    unk4C = file->At(file->offset3C);
    unk50 = (unsigned char *)file->At(file->offset40);
    unk54 = file->At(file->offset44);
    unk58 = file->At(file->offset48);
    unk5C = (Vector *)file->At(file->offset4C);
    unk60 = (unsigned char *)file->At(file->offset50);
    unk64 = (unsigned char *)file->At(file->offset54);
    unk68 = file->At(file->offset58);
    unk6C = file->At(file->offset5C);
    unk70 = file->At(file->offset60);
    unk74 = (Vector *)file->At(file->offset64);

    unsigned int sum = 0;
    for (unsigned int i = 0; i < unk40; i++) {
        sum += unk60[i];
    }
    unk90 = 0xFFFFFFFF;
    unk80 = 0;
    unk78 = (unk40 ? 2 : 0) | (unk3C ? 1 : 0);
    if (unk3C) {
        unk88 = (Vector *)AllocateAligned(unk3C * sizeof(Vector), sizeof(Vector));
    } else {
        unk88 = 0;
    }
    if (sum) {
        unk8C = (Vector *)AllocateAligned(sum * sizeof(Vector), sizeof(Vector));
    } else {
        unk8C = 0;
    }
}

// Free the working arrays. The file's data stays with the header.
Class_002BDC50::~Class_002BDC50() {
    if (unk8C) {
        func_0013DB98(unk8C);
    }
    if (unk88) {
        func_0013DB98(unk88);
    }
}

// An inactive shape has all four components cleared.
static inline void ClearVector(Vector &v) {
    v.q = ZeroVector();
}

// Scale the plane equation by the reciprocal length of its normal.
static inline void NormalizePlane(Vector &out, const Vector &plane) {
    float length = SquareRoot(Dot(plane.q, plane.q));
    out.q = MultiplyRowX(plane, PackX(1.0f / length));
}

// Store the transformed centre before replacing its homogeneous coordinate.
static inline void TransformPoint(Vector &dest, const Matrix &world, Quadword point) {
    Vector centre;
    centre.q = MultiplyRow(world.x.q, world.y.q, world.z.q, world.w.q, point);
    dest = centre;
}

// Balls and single-element parts store a centre in xyz and a radius in w.
// Take the arrays by reference. Both pointers are read again after the
// centre is stored. Only the instruction order shows the two asserts.
static inline void TransformSphere(Vector *const &out, Vector *const &in,
                                   unsigned short index, const Matrix &world, float scale) {
    Quadword point = WithUnitW(in[index].q);
    // The point is ready before the first matrix row is loaded.
    GAME_ASSERT();
    TransformPoint(out[index], world, point);
    Quadword radius = ScaleW(in[index].q, PackX(scale));
    // The radius is scaled before the destination pointer is read again.
    GAME_ASSERT();
    out[index].q = CopyW(out[index].q, radius);
}

// The length of a world matrix's x axis, which scales the radii of its shapes.
// The function does not match with Length.
static inline float UniformScale(const Matrix &world) {
    return SquareRoot(Dot(world.x.q, world.x.q));
}

// Update the working arrays in world space. Consecutive shapes can share
// their transform even across the boundary between balls and parts. Both loops
// select it in the same way. The shared inline functions tried do not match.
void Class_002BDC50::func_0013AA68() {
    unsigned short ball = 0, element = 0, part = 0;
    ServerAttachment *attachment = item->owner->attached;
    // Only the order shows this assert. The attachment is loaded before
    // the cached matrix index and scale are initialised.
    GAME_ASSERT();
    unsigned int last = 0xFFFFFFFF;
    Matrix world, planes;
    float scale = 1.0f;
    bool planesReady = false;
    int active = 1;
    unsigned int i;

    for (i = 0; i < unk3C; i++) {
        unsigned int number = unk50[ball];
        if (number != last) {
            last = number;
            active = attachment->NumberFlag(number);
            if (active) {
                world = attachment->World(number);
                planesReady = false;
                scale = UniformScale(world);
            }
        }
        if (!active) {
            ClearVector(unk88[ball]);
        } else {
            TransformSphere(unk88, unk5C, ball, world, scale);
        }
        ball++;
    }

    for (i = 0; i < unk40; i++) {
        unsigned int number = unk64[part];
        if (number != last) {
            last = number;
            active = attachment->NumberFlag(number);
            if (active) {
                world = attachment->World(number);
                planesReady = false;
                scale = UniformScale(world);
            }
        }
        if (unk60[part] == 1) {
            if (!active) {
                ClearVector(unk8C[element]);
            } else {
                TransformSphere(unk8C, unk74, element, world, scale);
            }
            element++;
        } else {
            if (active && !planesReady) {
                // Planes use the inverse transpose of the point transform.
                planes = func_00184ED0(func_001853D8(world));
                planesReady = true;
            }
            for (int left = unk60[part]; left > 0; left--) {
                if (!active) {
                    ClearVector(unk8C[element]);
                } else {
                    Vector plane;
                    plane.q = MultiplyRow(planes.x.q, planes.y.q, planes.z.q, planes.w.q,
                                          unk74[element].q);
                    NormalizePlane(unk8C[element], plane);
                }
                element++;
            }
        }
        part++;
    }
}
