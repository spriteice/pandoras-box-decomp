#include "game/ballHull.h"
#include "game/Class_002BA1B0.h"

// Copy the file. The debug data comes in a file of its own.
BallHullHeader::BallHullHeader(const BallHullFile *file) {
    tag = COLLISION_SERVER_TYPE;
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
    unk54 = (unsigned char *)file->At(file->offset44);
    unk58 = (unsigned char *)file->At(file->offset48);
    unk5C = (Vector *)file->At(file->offset4C);
    unk60 = (unsigned char *)file->At(file->offset50);
    unk64 = (unsigned char *)file->At(file->offset54);
    unk68 = (unsigned char *)file->At(file->offset58);
    unk6C = file->At(file->offset5C);
    unk70 = (unsigned char *)file->At(file->offset60);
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

const float BALL_HULL_PLANE_TOLERANCE = 0.001f;
const float BALL_HULL_PARALLEL_TOLERANCE = 1.0e-5f;
const float BALL_HULL_INTERSECTION_EPSILON = 1.0e-10f;
const float BALL_HULL_DEPTH_LIMIT = 1.0e10f;
// The lowest finite float, the t of a pair of balls and of a ball that reaches behind every
// plane of a part. The report of two balls never reads it, and func_0013CA50 makes it a
// depth of 0.
const float HULL_PAIR_LOWEST_T = -3.402823466e+38f;

// Clear all four components, as for an inactive shape.
static inline void ClearVector(Vector &v) {
    v.q = ZeroVector();
}

// Bring the world shapes up to date with their attachment.
static inline void RefreshHull(Class_002BDC50 &hull) {
    if (D_0029BDF8 != hull.unk80) {
        ServerAttachment *attachment = hull.item->owner->attached;
        attachment->Update();
        unsigned long serial = attachment->serial;
        if (hull.unk80 < serial) {
            hull.unk80 = serial;
            hull.func_0013AA68();
        }
    }
}

// The constant term of the segment's sphere equation.
static inline float SphereDistance(Quadword delta, Quadword sphere) {
    // The xy sum starts before the radius is squared.
    GAME_ASSERT();
    Quadword distance = SquaredLength(delta);
    Quadword radius = MultiplyW(sphere, sphere);
    // The direction product follows the transfer of the difference.
    GAME_ASSERT();
    return GetX(SubtractWFromX(distance, radius));
}

// The linear term of the sphere equation, doubled in VU0.
static inline float SphereLinear(Quadword direction, Quadword delta) {
    Quadword product = Multiply(direction, delta);
    // The direction length reaches the FPU before this sum starts.
    GAME_ASSERT();
    Quadword dot = SumXYZ(product);
    Quadword scale = PackX(2.0f);
    // The dot is doubled before the discriminant scale is loaded.
    GAME_ASSERT();
    return GetX(ScaleX(dot, scale));
}

// Remember both the crossing plane and the start of its part.
static inline void SetPlaneHit(BallHullHit &hit, float t, int part, int element, int i) {
    int first = element - i;
    // The hit time is stored inside the loop, before the padded join at 001396A0.
    GAME_ASSERT();
    hit.t = t;
    hit.first = first;
    // The part is stored before the element.
    GAME_ASSERT();
    hit.part = part;
    hit.element = element;
}

// Sift the new hit up the one-based heap.
static inline void PushHit(const BallHullHit &hit) {
    // The hit address is ready before the heap stride is loaded.
    GAME_ASSERT();
    D_0032F408[D_0032F400].hit = hit;
    float t = hit.t;
    int parent = D_0032F400 >> 1;
    int index = D_0032F400;
    while (parent > 0 && !(D_0032F408[parent].hit.t <= t)) {
        D_0032F408[index].hit = D_0032F408[parent].hit;
        D_0032F408[parent].hit = hit;
        index = parent;
        parent >>= 1;
    }
    D_0032F400++;
}

// Replace the nearest hit with the last, then sift it down.
static inline int PopHit(BallHullHit &hit) {
    if (D_0032F400 < 2) {
        return 0;
    }
    D_0032F400--;
    hit = D_0032F408[1].hit;
    if (D_0032F400 == 1) {
        return 1;
    }
    D_0032F408[1].hit = D_0032F408[D_0032F400].hit;
    int index = 1;
    int child = index << 1;
    while (child && child < D_0032F400) {
        int next = child + 1;
        if (next >= D_0032F400 || D_0032F408[child].hit.t < D_0032F408[next].hit.t) {
            next = child;
        }
        if (D_0032F408[index].hit.t <= D_0032F408[next].hit.t) {
            break;
        }
        BallHullHit temp = D_0032F408[next].hit;
        D_0032F408[next].hit = D_0032F408[index].hit;
        D_0032F408[index].hit = temp;
        index = next;
        child = index << 1;
    }
    return 1;
}

// Each element selects a variable-sized surface record.
static inline char *SurfaceRecord(const Class_002BDC50 &hull, const unsigned char *table,
                                  unsigned short element) {
    return hull.unk4C + table[element] * hull.unk48;
}

// Find the surface of the element being tested.
static inline char *HullSurface(const Class_002BDC50 &hull, unsigned char *const &indices,
                                unsigned short element) {
    if (!hull.unk44) {
        return 0;
    }
    return SurfaceRecord(hull, indices, element);
}

// Look up a surface for a hit removed from the heap.
static inline char *HullSurface(const Class_002BDC50 &hull, unsigned char *const &indices,
                                const BallHullHit &hit) {
    if (!hull.unk44) {
        return 0;
    }
    // The lookups align 00139958 and 00139970 in slot 5 and 0013A050 in slot 6.
    GAME_ASSERT();
    return SurfaceRecord(hull, indices, hit.element);
}

// Slot 9 passes the popped element by value. Passing it by reference as in
// slots 5 and 6 moves its load past the test for a surface table. A value
// in slot 6 loses the second load of the element after the surface test.
static inline char *HitSurface(const Class_002BDC50 &hull, unsigned char *const &indices,
                               unsigned short element) {
    if (!hull.unk44) {
        return 0;
    }
    // The join after the lookup is padded at 0013B4B8.
    GAME_ASSERT();
    return SurfaceRecord(hull, indices, element);
}

// Both kinds of normal are unit directions with w cleared.
static inline void HullNormal(Vector &normal, const Vector &v) {
    normal = NormalizeDirection(v);
    normal.q = ClearW(normal.q);
}

// Keep the endpoints by reference when computing the segment direction.
static inline Quadword Difference(const Vector &end, const Vector &start) {
    return Subtract(end.q, start.q);
}

// Test the segment against active parts and report hits nearest first.
int Class_002BDC50::Slot5(Vector start, Vector end) {
    if (D_0032F170.unkC & COLLISION_QUERY_SKIP_HULLS) {
        return 0;
    }
    Vector direction;
    direction.q = Difference(end, start);
    // The direction is stored before the bounds are read.
    GAME_ASSERT();
    Quadword offset = Subtract(start.q, bounds.q);
    float c = SphereDistance(offset, bounds.q);
    float a = Dot(direction.q, direction.q);
    float b = SphereLinear(direction.q, offset);
    float disc = b * b - a * 4.0f * c;
    if (disc <= 0.0f) {
        return 0;
    }
    float root = SquareRoot(disc);
    if ((a + a) < -b - root || root < b) {
        return 0;
    }

    bool hasParts = unk40 != 0;
    CollisionCallback callback = D_0032F170.unk8;
    unsigned char count = hasParts ? unk40 : unk3C;
    Vector *shapes = hasParts ? unk8C : unk88;
    D_0032F400 = 1;
    RefreshHull(*this);

    BallHullHit hit;
    unsigned short element = 0;
    for (int part = 0; part < count; part++) {
        Quadword zero = ZeroVector();
        // The zero vector precedes the element address calculation.
        GAME_ASSERT();
        if (EqualWords(shapes[element].q, zero)) {
            element += hasParts ? unk60[part] : 1;
            // The inactive step and the active path are padded at 00139408 and 00139418.
            GAME_ASSERT();
            continue;
        }
        if (!hasParts || unk60[part] == 1) {
            Quadword sphere = shapes[element].q;
            element++;
            // The sphere is loaded before the start point.
            GAME_ASSERT();
            Quadword delta = Subtract(start.q, sphere);
            Quadword distance = SquaredLength(delta);
            // The distance sum finishes before the radius is squared.
            GAME_ASSERT();
            Quadword radius = MultiplyW(sphere, sphere);
            float c = GetX(SubtractWFromX(distance, radius));
            if (c < 0.0f) {
                continue;
            }
            float a = Dot(direction.q, direction.q);
            float b = SphereLinear(direction.q, delta);
            float disc = b * b - a * 4.0f * c;
            if (disc <= 0.0f) {
                continue;
            }
            float t = (-b - SquareRoot(disc)) / (a + a);
            if (t >= 0.0f && t <= 1.0f) {
                hit.t = t;
                hit.part = part;
                hit.element = element - 1;
                // The part is stored before taking the address of the hit.
                GAME_ASSERT();
                PushHit(hit);
            }
        } else {
            int planes = unk60[part];
            float best = -1.0f;
            for (int i = 0; i < planes; i++) {
                Quadword plane = shapes[element].q;
                element++;
                float ds = Dot4(start.q, plane);
                if (ds < 0.0f) {
                    continue;
                }
                float de = Dot4(end.q, plane);
                if (de >= 0.0f) {
                    continue;
                }
                float t = ds / (ds - de);
                if (t > best) {
                    best = t;
                    SetPlaneHit(hit, best, part, element - 1, i);
                }
            }
            if (best >= 0.0f) {
                PushHit(hit);
            }
        }
    }

    while (PopHit(hit)) {
        char *surface = hasParts ? HullSurface(*this, unk70, hit)
                                 : HullSurface(*this, unk58, hit);
        if (surface) {
            unsigned int *mask = (unsigned int *)(surface + D_0029BCFC);
            // The surface mask address is formed before the query mask is read.
            GAME_ASSERT();
            if (*mask & D_0032F170.unk4) {
                continue;
            }
        }
        Quadword point = Add(start.q, MultiplyRowX(direction, PackX(hit.t)));
        if (!hasParts || unk60[hit.part] == 1) {
            Vector normal;
            normal.q = Subtract(point, shapes[hit.element].q);
            D_002C7790.unk0.q = point;
            HullNormal(D_002C7790.unk10, normal);
            // The cleared normal is stored before loading the hit time.
            GAME_ASSERT();
            D_002C7790.depth = hit.t;
            D_002C7790.unk34 = hasParts ? unk64[hit.part] : unk50[hit.part];
            D_002C7790.unk2C = surface;
            D_002C7790.unk38 = hasParts ? unk68[hit.part] : unk54[hit.part];
        } else {
            int planes = unk60[hit.part];
            element = hit.first;
            for (int i = 0; i < planes; i++, element++) {
                if (element != hit.element && Dot4(point, shapes[element].q) > BALL_HULL_PLANE_TOLERANCE) {
                    goto nextHit;
                }
            }
            D_002C7790.unk0.q = point;
            D_002C7790.unk10 = shapes[hit.element];
            HullNormal(D_002C7790.unk10, D_002C7790.unk10);
            // The plane normal is finished before loading the hit time.
            GAME_ASSERT();
            D_002C7790.depth = hit.t;
            D_002C7790.unk34 = hasParts ? unk64[hit.part] : unk50[hit.part];
            D_002C7790.unk2C = surface;
            D_002C7790.unk38 = hasParts ? unk68[hit.part] : unk54[hit.part];
        }
        if (callback) {
            int result = D_0032F170.unk8();
            if (result == COLLISION_CONTINUE) {
                continue;
            }
            if (result == COLLISION_STOP) {
                return result;
            }
        }
        return 1;
    nextHit:
        continue;
    }
    return 0;
}

// Test the sphere against the active balls and report hits nearest first.
int Class_002BDC50::Slot6(Vector centre, float radius) {
    if (D_0032F170.unkC & COLLISION_QUERY_SKIP_HULLS) {
        return 0;
    }
    // Only the balls are tested. The switched-off case for the parts shows in
    // the frame, which keeps its stack slots. Its text follows the segment
    // test. Nothing left in the function shows the text itself.
    const bool hasParts = false;
    unsigned char count = hasParts ? unk40 : unk3C;
    Vector *shapes = hasParts ? unk8C : unk88;
    D_0032F400 = 1;
    CollisionCallback callback = D_0032F170.unk8;
    RefreshHull(*this);

    BallHullHit hit;
    unsigned short part = 0;
    unsigned short element = 0;
    for (int i = 0; i < count; i++, part++) {
        Quadword zero = ZeroVector();
        // The zero vector precedes the load of the ball.
        GAME_ASSERT();
        Quadword ball = shapes[element].q;
        if (EqualWords(ball, zero)) {
            // The step reads the part's element count although the shape is a ball.
            element += unk60[part];
            continue;
        }
        if (!hasParts || unk60[part] == 1) {
            element++;
            Quadword delta = Subtract(centre.q, ball);
            // The element increment starts before the centre is loaded.
            GAME_ASSERT();
            Quadword squared = SquaredLength(delta);
            // The distance is summed before the radius is added.
            GAME_ASSERT();
            Quadword packedRadius = PackX(radius);
            float distance = GetX(squared);
            // The squared distance reaches the FPU before the radii are added.
            GAME_ASSERT();
            Quadword grown = AddXToW(ball, packedRadius);
            float reach = GetW(grown);
            if (distance < reach * reach) {
                // Measure the gap to the ball's surface in query radii.
                Quadword length = PackX(SquareRoot(distance));
                // The square root reaches VU0 before the hit stores begin.
                GAME_ASSERT();
                float t = GetX(SubtractWFromX(length, ball)) / radius;
                hit.part = part;
                hit.element = element - 1;
                hit.t = t;
                PushHit(hit);
            }
        } else {
            int planes = unk60[part];
            float best = -1.0f;
            for (int i = 0; i < planes; i++) {
                Quadword plane = shapes[element].q;
                element++;
                float distance = Dot4(centre.q, plane);
                if (distance > radius) {
                    continue;
                }
                float t = distance / radius;
                if (t > best) {
                    best = t;
                    SetPlaneHit(hit, best, part, element - 1, i);
                }
            }
            if (best >= 0.0f) {
                PushHit(hit);
            }
        }
    }

    while (PopHit(hit)) {
        char *surface = hasParts ? HullSurface(*this, unk70, hit)
                                 : HullSurface(*this, unk58, hit);
        if (surface) {
            unsigned int *mask = (unsigned int *)(surface + D_0029BCFC);
            // The surface mask address is formed before the query mask is read.
            GAME_ASSERT();
            if (*mask & D_0032F170.unk4) {
                continue;
            }
        }

        // Only the switched-off case reads this. Set inside that case, it changes
        // the registers of the first loop.
        element = hit.first;
        if (!hasParts || unk60[hit.part] == 1) {
            // Locate the contact along the line between the two centres.
            Quadword ball = shapes[hit.element].q;
            Vector normal;
            normal.q = Subtract(centre.q, ball);
            // The centre is loaded again after the difference is taken.
            GAME_ASSERT();
            float s = radius * hit.t;
            Vector &point = D_002C7790.unk0;
            Quadword grown = AddXToW(ball, PackX(s));
            float k = s / GetW(grown);
            Quadword offset = ScaleVector(normal.q, PackX(k));
            // The centre is read only after the offset has been scaled.
            GAME_ASSERT();
            point.q = Subtract(centre.q, offset);
            // The contact point is stored before the normal is squared.
            GAME_ASSERT();
            HullNormal(D_002C7790.unk10, normal);
        } else {
            int planes = unk60[hit.part];
            Quadword plane = shapes[hit.element].q;
            Quadword point = Subtract(centre.q, ScaleVector(plane, PackX(radius * hit.t)));
            for (int i = 0; i < planes; i++, element++) {
                if (element != hit.element && Dot4(point, shapes[element].q) > BALL_HULL_PLANE_TOLERANCE) {
                    goto nextHit;
                }
            }
            D_002C7790.unk0.q = point;
            D_002C7790.unk10 = shapes[hit.element];
            HullNormal(D_002C7790.unk10, D_002C7790.unk10);
        }
        D_002C7790.depth = hit.t;
        D_002C7790.unk34 = hasParts ? unk64[hit.part] : unk50[hit.part];
        D_002C7790.unk2C = surface;
        D_002C7790.unk38 = hasParts ? unk68[hit.part] : unk54[hit.part];
        if (callback) {
            int result = D_0032F170.unk8();
            if (result == COLLISION_CONTINUE) {
                continue;
            }
            if (result == COLLISION_STOP) {
                return result;
            }
        }
        return 1;
    nextHit:
        continue;
    }
    return 0;
}

// The moving sphere test always misses this hull.
int Class_002BDC50::Slot7(Vector sphere, Vector displacement) {
    return 0;
}

// Test a point against active balls or parts, optionally measuring its depth.
// The plane loop has a padded head at 0013A3F8 and Dot4 aligns its exit at 0013A450.
int Class_002BDC50::Slot8(Vector point) {
    CollisionCallback callback = D_0032F170.unk8;
    bool hasParts = unk40 != 0;
    int wantDepth = D_0032F170.unkC & COLLISION_QUERY_DEPTH;
    unsigned char count = hasParts ? unk40 : unk3C;
    Vector *shapes = hasParts ? unk8C : unk88;
    RefreshHull(*this);

    unsigned short element = 0;
    unsigned short part = 0;
    float depth = 0.0f;
    for (int i = 0; i < count; i++, part++) {
        Quadword zero = ZeroVector();
        // Only the order shows this assert. Zero precedes the element address.
        GAME_ASSERT();
        if (EqualWords(shapes[element].q, zero)) {
            element += unk60[part];
            continue;
        }
        unsigned short first = element;
        int planes = unk60[part];
        char *surface = hasParts ? HullSurface(*this, unk70, element)
                                 : HullSurface(*this, unk58, element);
        if (surface) {
            unsigned int *mask = (unsigned int *)(surface + D_0029BCFC);
            // The surface mask address is formed before the query mask is read.
            GAME_ASSERT();
            if (*mask & D_0032F170.unk4) {
                element = first + planes;
                continue;
            }
        }
        if (!hasParts || planes == 1) {
            Quadword ball = shapes[element].q;
            element++;
            // The element increment finishes before the point is loaded.
            GAME_ASSERT();
            Quadword delta = Subtract(point.q, ball);
            float distanceSquared = Dot(delta, delta);
            float radiusSquared = GetW(MultiplyW(ball, ball));
            bool inside = distanceSquared < radiusSquared;
            if (!inside) {
                continue;
            }
            if (wantDepth) {
                // The assert in Dot aligns the plane case at 0013A3E8.
                float length = SquareRoot(Dot(delta, delta));
                depth = GetW(SubtractXFromW(ball, PackX(length)));
            }
        } else {
            // The depth call keeps its own start index apart from the step on a miss.
            unsigned short planeStart = element;
            for (int j = 0; j < planes; j++) {
                Quadword plane = shapes[element].q;
                element++;
                if (Dot4(point.q, plane) > 0.0f) {
                    goto outside;
                }
            }
            if (wantDepth) {
                depth = func_0013A570(point.q, (BallHullSurface *)surface, shapes + planeStart,
                                      planes);
            }
        }
        // A point has no surface normal.
        D_002C7790.unk0 = point;
        ClearVector(D_002C7790.unk10);
        D_002C7790.depth = depth;
        D_002C7790.unk34 = hasParts ? unk64[part] : unk50[part];
        D_002C7790.unk2C = surface;
        D_002C7790.unk38 = hasParts ? unk68[part] : unk54[part];
        if (callback) {
            int result = D_0032F170.unk8();
            if (result == COLLISION_CONTINUE) {
                continue;
            }
            if (result == COLLISION_STOP) {
                return result;
            }
        }
        return 1;
    outside:
        element = first + planes;
    }
    return 0;
}

// Normalize the direction in place. One stack slot holds the raw direction and
// then the normalized one.
static inline Vector SurfaceDirection(const BallHullSurface *surface) {
    FloatVector v(surface->unk21, surface->unk22, surface->unk23);
    v.q = NormalizeDirection(v).q;
    return v;
}

// Measure a point's depth as a fraction along the surface direction, or
// as its shortest distance to a bounding plane. The first loop is padded at
// 0013A628 and the asserts in the second align the return at 0013A750.
float func_0013A570(Quadword point, const BallHullSurface *surface,
                    const Vector *planes, int count) {
    float depth = BALL_HULL_DEPTH_LIMIT;
    if (surface->unk20) {
        Vector direction = SurfaceDirection(surface);
        float low = -depth;
        float high = depth;
        while (count--) {
            Quadword plane = planes++->q;
            float den = Dot4(plane, direction.q);
            if (__builtin_fabsf(den) < BALL_HULL_PARALLEL_TOLERANCE) {
                continue;
            }
            float t = Dot4(plane, point) / den;
            if (t < 0.0f) {
                low = low >? t;
            } else {
                high = high <? t;
            }
        }
        depth = high < low ? 0.0f : high / (high - low);
    } else {
        while (count--) {
            Quadword plane = planes++->q;
            float d = Dot4(point, plane);
            float length = SquareRoot(Dot(plane, plane));
            depth = depth <? -(d / length);
        }
    }
    return depth;
}

// Report the overlapping ball's centre and radius and the direction to the query.
static inline void SetBallHit(CollisionHit &hit, Quadword ball, const Vector &delta) {
    hit.unk0.q = WithUnitW(ball);
    HullNormal(hit.unk10, delta);
    // The normal is stored with w cleared before the radius is read.
    GAME_ASSERT();
    hit.depth = GetW(ball);
}

// Count overlapping balls in file order, reporting each centre and radius.
// The assert in SetBallHit aligns the join after the surface lookup at 0013A8F0.
int Class_002BDC50::Slot10(Vector centre, float radius) {
    if (!unk3C) {
        return 0;
    }
    RefreshHull(*this);
    int hits = 0;
    unsigned short element = 0;
    for (unsigned int i = 0; i < unk3C; i++, element++) {
        Quadword ball = unk88[element].q;
        Vector delta;
        delta.q = Subtract(centre.q, ball);
        Quadword squared = SquaredLength(delta.q);
        // The sum finishes before the radius reaches VU0.
        GAME_ASSERT();
        Quadword packedRadius = PackX(radius);
        float distance = GetX(squared);
        // The squared distance reaches the FPU before the radii are added.
        GAME_ASSERT();
        float reach = GetW(AddXToW(ball, packedRadius));
        if (distance < reach * reach) {
            hits++;
            if (D_0032F170.unk8) {
                SetBallHit(D_002C7790, ball, delta);
                D_002C7790.unk34 = unk50[element];
                D_002C7790.unk2C = HullSurface(*this, unk58, element);
                D_002C7790.unk38 = unk54[element];
                if (D_0032F170.unk8() == COLLISION_STOP) {
                    return hits;
                }
            }
        }
    }
    return hits;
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

// Transform the bounding sphere and keep a copy for the segment test.
int Class_002BDC50::Slot3(Vector *sphere) {
    ServerAttachment *attachment = item->owner->attached;
    Matrix world = attachment->WorldCopy(Slot4());
    Quadword point = WithUnitW(unk10.q);
    // The point is ready before the first matrix row is loaded.
    GAME_ASSERT();
    TransformPoint(bounds, world, point);
    Quadword scale = PackX(UniformScale(world));
    // The scale reaches VU0 before any saved register is restored.
    GAME_ASSERT();
    Quadword radius = ScaleW(unk10.q, scale);
    bounds.q = CopyW(bounds.q, radius);
    *sphere = bounds;
    return 1;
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

// Check for a newer attachment serial at most once per frame. The assert in
// ServerAttachment::Update aligns the join at 0013AF30.
void Class_002BDC50::func_0013AED0() {
    unsigned int frame = D_0032ED58;
    if (unk90 == frame) {
        return;
    }
    unk90 = frame;
    RefreshHull(*this);
}

// Sift a ball contact up the heap by depth. The loop head is padded at 0013B1F0.
static inline void PushHit(const HullShapeHit &hit) {
    // The local contact is complete before the next heap index is read.
    GAME_ASSERT();
    D_002C7940[D_00330008].hit = hit;
    int index = D_00330008;
    int parent = index >> 1;
    while (parent > 0 && !(D_002C7940[parent].hit.t <= hit.t)) {
        // The parent's offset is computed again for the copies.
        GAME_ASSERT();
        D_002C7940[index].hit = D_002C7940[parent].hit;
        D_002C7940[parent].hit = hit;
        index = parent;
        parent >>= 1;
    }
    D_00330008++;
}

// Replace the nearest contact with the last, then sift it down. On equal depths
// it chooses the left child, unlike the heap of slots 5 and 6.
static inline int PopHit(HullShapeHit &hit) {
    if (D_00330008 < 2) {
        return 0;
    }
    D_00330008--;
    hit = D_002C7940[1].hit;
    if (D_00330008 == 1) {
        return 1;
    }
    D_002C7940[1].hit = D_002C7940[D_00330008].hit;
    int index = 1;
    int child = index << 1;
    while (child < D_00330008) {
        int right = child + 1;
        int next;
        if (right >= D_00330008 || D_002C7940[child].hit.t <= D_002C7940[right].hit.t) {
            next = child;
        } else {
            next = right;
        }
        if (D_002C7940[index].hit.t <= D_002C7940[next].hit.t) {
            break;
        }
        HullShapeHit temp = D_002C7940[next].hit;
        D_002C7940[next].hit = D_002C7940[index].hit;
        D_002C7940[index].hit = temp;
        index = next;
        child = index << 1;
    }
    return 1;
}

// Report a contact as a point with w = 1 and a direction with w = 0.
static inline void SetContact(CollisionHit &hit, const Vector &point, const Vector &normal) {
    hit.unk0 = point;
    hit.unk0.q = WithUnitW(hit.unk0.q);
    // The point is stored with w set before the normal is read.
    GAME_ASSERT();
    hit.unk10 = normal;
    hit.unk10.q = ClearW(hit.unk10.q);
    // The normal is stored before the depth is read in func_0013B048.
    // The next branch target there is padded at 0013B498.
    GAME_ASSERT();
}

// Refresh this hull. Another hull is refreshed too, and the table has the test for
// the pair. Against shape 4, test the balls, or the bounds without any.
int Class_002BDC50::Slot9(Class_002BDD10 *other, BallHullState *state, BallHullState *otherState) {
    func_0013AED0();
    if (other->Slot2() != SHAPE_002BDB90) {
        Class_002BDC50 *hull = static_cast<Class_002BDC50 *>(other);
        hull->func_0013AED0();
        unsigned int index = (unk78 << 2) | hull->unk78;
        // The shape 4 path is padded at 0013AFF8.
        GAME_ASSERT();
        return D_0029BE70[index](this, hull, state, otherState);
    }
    if (unk3C) {
        return func_0013B048(this, other, state, otherState);
    }
    return func_0013B538(this, other, state, otherState);
}

// Test the active balls against the other shape, then report the contacts nearest
// first. Returns how many callbacks did not ask to continue. The two loops have
// padded heads at 0013B100 and 0013B2A0.
extern "C" int func_0013B048(Class_002BDC50 *hull, Class_002BDD10 *other,
                             BallHullState *state, BallHullState *otherState) {
    unsigned short element = 0, part = 0;
    HullShapeHit hit;
    D_00330008 = 1;
    D_0032F170 = *state;
    unsigned int balls = hull->unk3C;
    for (unsigned int i = 0; i < balls; i++, element++, part++) {
        Vector zero;
        zero.q = ZeroVector();
        Vector ball = hull->unk88[element];
        if (EqualWords(ball.q, zero.q)) {
            continue;
        }
        if (other->Slot7(ball, zero)) {
            hit.part = part;
            hit.element = element;
            hit.t = D_002C7790.depth;
            hit.point.q = D_002C7790.unk0.q;
            hit.normal.q = D_002C7790.unk10.q;
            hit.surface = D_002C7790.unk2C;
            PushHit(hit);
        }
    }

    int count = 0;
    while (PopHit(hit)) {
        SetContact(D_002C7790, hit.point, hit.normal);
        D_002C7790.depth = hit.t;
        D_002C7790.owner = 0;
        D_002C7790.unk2C = hit.surface;
        D_002C7790.unk30 = HitSurface(*hull, hull->unk58, hit.element);
        D_002C7790.unk34 = 0;
        D_002C7790.unk36 = hull->unk50[hit.part];
        D_002C7790.server = static_cast<BallHullItem *>(other->item)->server;
        D_002C7790.unk38 = 0;
        int result = state->unk8();
        if (result != COLLISION_CONTINUE) {
            count++;
            if (result == COLLISION_STOP) {
                return count;
            }
        }
    }
    return count;
}

// Without balls, test the bounding sphere. The depth and the other shape's surface
// stay as its slot 7 left them. Returns whether the callback did not ask to
// continue. The bounds are read before the query is copied.
extern "C" int func_0013B538(Class_002BDC50 *hull, Class_002BDD10 *other,
                             BallHullState *state, BallHullState *otherState) {
    Vector bounds = hull->bounds;
    Vector zero;
    zero.q = ZeroVector();
    int count = 0;
    D_0032F170 = *state;
    if (other->Slot7(bounds, zero)) {
        SetContact(D_002C7790, D_002C7790.unk0, D_002C7790.unk10);
        D_002C7790.owner = 0;
        D_002C7790.server = static_cast<BallHullItem *>(other->item)->server;
        D_002C7790.unk34 = 0;
        D_002C7790.unk36 = 0;
        D_002C7790.unk30 = 0;
        D_002C7790.unk38 = 0;
        count = state->unk8() != COLLISION_CONTINUE;
    }
    return count;
}

// Test the pairs of active balls in file order. Touching balls count. Returns 1 at
// the first pair with a callback that does not ask to continue. The loop heads are
// padded at 0013B6A8 and 0013B6E8.
extern "C" int func_0013B648(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB) {
    HullPair pair;
    unsigned int countA = a->unk3C;
    Vector *ballsA = a->unk88;
    unsigned int countB = b->unk3C;
    Vector *ballsB = b->unk88;
    for (unsigned int i = 0; i < countA; i++) {
        Quadword zero = ZeroVector();
        Vector ballA = ballsA[i];
        if (EqualWords(ballA.q, zero)) {
            continue;
        }
        for (unsigned int j = 0; j < countB; j++) {
            Vector ballB = ballsB[j];
            if (EqualWords(ballB.q, zero)) {
                continue;
            }
            Quadword reach = AddW(ballA.q, ballB.q);
            Quadword squared = MultiplyW(reach, reach);
            Quadword delta = Subtract(ballA.q, ballB.q);
            float reachSquared = GetW(squared);
            // The FPU gets the squared reach before the components of delta are squared.
            GAME_ASSERT();
            float distanceSquared = Dot(delta, delta);
            if (distanceSquared - reachSquared <= 0.0f) {
                pair.ballA = i;
                pair.elementA = i;
                pair.t = HULL_PAIR_LOWEST_T;
                pair.partB = j;
                pair.elementB = j;
                if (func_0013C3C0(a, b, stateA, stateB, &pair)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// Sift the pair up the heap by t. The loop head of the first copy is padded at 0013B9C8.
static inline void PushHit(const HullPair &hit) {
    // The pair of a ball and a sphere is stored before the heap index is read.
    GAME_ASSERT();
    D_00330010[D_0033000C].hit = hit;
    float t = hit.t;
    int index = D_0033000C;
    int parent = index >> 1;
    while (parent > 0 && !(D_00330010[parent].hit.t <= t)) {
        // The parent offset is computed again for the copies, as for HullShapeHit.
        GAME_ASSERT();
        D_00330010[index].hit = D_00330010[parent].hit;
        D_00330010[parent].hit = hit;
        index = parent;
        parent >>= 1;
    }
    D_0033000C++;
}

// Replace the pair with the lowest t with the last, then sift it down. On equal t it
// chooses the left child, as for HullShapeHit. The loop head is padded at 0013BE80.
static inline int PopHit(HullPair &hit) {
    if (D_0033000C < 2) {
        return 0;
    }
    D_0033000C--;
    hit = D_00330010[1].hit;
    if (D_0033000C == 1) {
        return 1;
    }
    D_00330010[1].hit = D_00330010[D_0033000C].hit;
    int index = 1;
    int child = index << 1;
    while (child < D_0033000C) {
        int next = child + 1;
        if (next >= D_0033000C || D_00330010[child].hit.t <= D_00330010[next].hit.t) {
            next = child;
        }
        if (D_00330010[index].hit.t <= D_00330010[next].hit.t) {
            break;
        }
        HullPair temp = D_00330010[next].hit;
        D_00330010[next].hit = D_00330010[index].hit;
        D_00330010[index].hit = temp;
        index = next;
        child = index << 1;
    }
    return 1;
}

// Fill in the pair of a ball and one plane of a part.
static inline void SetPlaneHit(HullPair &pair, float t, int ball, int part, int elementA,
                               int elementB, int firstB) {
    pair.elementA = elementA;
    pair.firstB = firstB;
    pair.t = t;
    pair.ballA = ball;
    pair.partB = part;
    // The plane is stored last, after the part, for a crossing and for a negative distance.
    GAME_ASSERT();
    pair.elementB = elementB;
}

// The same for the plane that a ball crosses at t. The plane is the i-th of its part.
static inline void SetCrossing(HullPair &pair, float t, int ball, int part, int elementA,
                               int elementB, int i) {
    int first = elementB - i;
    // Without this assert the compiler keeps the pair in registers during the plane loop
    // and stores it afterwards.
    GAME_ASSERT();
    SetPlaneHit(pair, t, ball, part, elementA, elementB, first);
}

// The signed distance from the ball's centre to the plane, less the ball's radius.
static inline float BallPlaneDistance(Quadword ball, Quadword plane) {
    float offset = GetW(SubtractW(plane, ball));
    Quadword product = Multiply(ball, plane);
    // The offset reaches the FPU before the sum starts. The start of the second distance is
    // padded at 0013BB30, but the assert in SetPlaneHit explains that too.
    GAME_ASSERT();
    Quadword sum = SumXYZ(product);
    Quadword w = PackX(offset);
    // The offset is added before the FPU gets zero for the comparison.
    GAME_ASSERT();
    return GetX(AddToX(sum, w));
}

// Test the active balls of a against the parts of b, then report the pairs, lowest t
// first. Returns 1 at the first pair with a callback that does not ask to continue, or 0.
// The code allows for a moving ball, but the movement is zero. Both distances to a plane are
// the same, so no ball crosses one, and a part with planes gives a pair if the ball's centre is
// less than its radius outside each plane. A zero plane is skipped but not counted, so a part
// that has one gives none. A part without elements pushes whatever the pair still holds,
// filled or not. The sphere test gets a zero displacement and probably always misses, see
// func_0013CA50.
// The head of the ball loop is padded at 0013B848.
extern "C" int func_0013B7E8(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB) {
    HullPair pair;
    unsigned short elementA = 0, ball = 0;
    int balls = a->unk3C;
    D_0033000C = 1;
    for (int i = 0; i < balls; i++, ball++) {
        Vector start = a->unk88[elementA];
        elementA++;
        if (EqualWords(start.q, ZeroVector())) {
            continue;
        }
        int parts = b->unk40;
        unsigned short elementB = 0, part = 0;
        for (int j = 0; j < parts; j++, part++) {
            if (b->unk60[part] == 1) {
                Vector displacement;
                displacement.q = ZeroVector();
                Vector sphere = b->unk8C[elementB];
                elementB++;
                if (EqualWords(sphere.q, ZeroVector())) {
                    continue;
                }
                float reach = GetW(AddW(start.q, sphere.q));
                if (func_0013D328(start, displacement, sphere, reach, 0)) {
                    pair.elementA = elementA - 1;
                    pair.elementB = elementB - 1;
                    pair.t = D_002C7790.depth;
                    pair.ballA = ball;
                    pair.partB = part;
                    PushHit(pair);
                }
            } else {
                int planes = b->unk60[part];
                float closest = HULL_PAIR_LOWEST_T;
                float best = -1.0f;
                int inside = 0;
                for (int k = 0; k < planes; k++) {
                    Quadword plane = b->unk8C[elementB].q;
                    elementB++;
                    if (EqualWords(plane, ZeroVector())) {
                        continue;
                    }
                    float first = BallPlaneDistance(start.q, plane);
                    if (first < 0.0f) {
                        inside++;
                        if (closest < first) {
                            closest = first;
                            int planeIndex = elementB - 1;
                            SetPlaneHit(pair, HULL_PAIR_LOWEST_T, ball, part, elementA - 1,
                                        planeIndex, planeIndex - k);
                        }
                    } else {
                        float second = BallPlaneDistance(start.q, plane);
                        if (second >= 0.0f) {
                            continue;
                        }
                        float t = first / (first - second);
                        if (best < t) {
                            best = t;
                            SetCrossing(pair, t, ball, part, elementA - 1, elementB - 1, k);
                        }
                    }
                }
                if (best >= 0.0f) {
                    PushHit(pair);
                }
                if (inside >= b->unk60[part]) {
                    PushHit(pair);
                }
            }
        }
    }

    while (PopHit(pair)) {
        int result;
        if (b->unk60[pair.partB] == 1) {
            result = func_0013C6A0(a, b, stateA, stateB, &pair);
        } else {
            result = func_0013CA50(a, b, stateA, stateB, &pair);
        }
        if (result) {
            return 1;
        }
    }
    return 0;
}

// Test the balls of b against the parts of a.
extern "C" int func_0013C020(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB) {
    return func_0013B7E8(b, a, stateB, stateA);
}

// Test the sphere against the hull's balls for the state's query, without its callback.
static inline int TestSphere(Class_002BDC50 *hull, Vector &centre, float radius,
                             BallHullState *state) {
    centre.q = WithUnitW(centre.q);
    D_0032F170 = *state;
    D_0032F170.unk8 = 0;
    return hull->Slot6(centre, radius);
}

// Name the other hull and call the callback. Slot 6 has filled in the rest of the hit.
static inline int ReportSphereHit(Class_002BDC50 *other, BallHullState *state, float depth) {
    D_002C7790.depth = depth;
    D_002C7790.owner = other->item->owner;
    D_002C7790.server = static_cast<BallHullItem *>(other->item)->server;
    D_002C7790.unk36 = 0;
    D_002C7790.unk30 = 0;
    D_002C7790.unk38 = 0;
    return state->unk8() != COLLISION_CONTINUE;
}

// Test two hulls that have only parts by their bounding spheres. Both must hit before either
// callback runs. The first hit is kept for the second callback. Without a callback, a count
// stays as slot 6 returned it. Slot 6 only tests balls, so this probably always returns 0.
extern "C" int func_0013C050(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB) {
    // Both depths use one 1.0, loaded before either sphere is read. With a literal in each,
    // the function does not match.
    float one = 1.0f;
    Vector centre = b->bounds;
    // Only the order shows this assert and the next. The calculation of the radius starts
    // before the query is copied.
    GAME_ASSERT();
    float radiusB = GetW(centre.q);
    int countA = TestSphere(a, centre, radiusB, stateB);
    CollisionHit saved = D_002C7790;
    if (!countA) {
        return 0;
    }

    centre = a->bounds;
    GAME_ASSERT();
    float radiusA = GetW(centre.q);
    int countB = TestSphere(b, centre, radiusA, stateA);
    D_0032F170.unk8 = stateA->unk8;
    if (!countB) {
        return 0;
    }

    if (stateA->unk8) {
        countA = ReportSphereHit(b, stateA, (one - D_002C7790.depth) * radiusA);
    }
    if (stateB->unk8) {
        D_0032F170 = *stateB;
        D_002C7790 = saved;
        countB = ReportSphereHit(a, stateB, (one - D_002C7790.depth) * radiusB);
    }
    return countA + countB;
}

// The result is a bool that the caller tests again. A direct comparison there does not match.
static inline bool HasLargerBounds(const Class_002BDC50 &a, const Class_002BDC50 &b) {
    return GetW(a.bounds.q) > GetW(b.bounds.q);
}

// Test the balls of the hull with the smaller bounding sphere against the parts of the
// other. If both have the same radius, the balls are those of a.
extern "C" int func_0013C348(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB) {
    if (HasLargerBounds(*a, *b)) {
        return func_0013B7E8(b, a, stateB, stateA);
    }
    return func_0013B7E8(a, b, stateA, stateB);
}

// The normal points from the other centre to the first. Find the contact on the first ball.
static inline Quadword BallContact(Vector &normal, Quadword ball, Quadword other) {
    Vector delta;
    delta.q = Subtract(ball, other);
    HullNormal(normal, delta);
    // The cleared normal is stored before scaling it by the radius.
    GAME_ASSERT();
    Quadword point = WithUnitW(Subtract(ball, ScaleVectorW(normal.q, ball)));
    // The point is finished before func_0013C3C0 reads the numbers of the balls and
    // func_0013C6A0 the first callback.
    GAME_ASSERT();
    return point;
}

// Reverse the direction for the callback on the second hull.
static inline Quadword ReverseNormal(Quadword zero, Quadword normal) {
    Quadword reverse = Subtract(zero, normal);
    // Both reports store the reversed normal before reading the item's owner.
    GAME_ASSERT();
    return reverse;
}

// Report two touching balls to each hull's callback. Returns how many did not ask to
// continue. The point and the depth of 0 are written once, even without a callback.
// The first surface lookup is padded at 0013C4A0, the joins after both at 0013C4C0 and
// 0013C4F0, and the end of the second callback's block at 0013C668.
extern "C" int func_0013C3C0(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair) {
    unsigned short elementA = pair->elementA, elementB = pair->elementB;
    Vector ball = a->unk88[elementA];
    Vector other = b->unk88[elementB];
    Vector normal, point;
    point.q = BallContact(normal, ball.q, other.q);
    int countA = 0, countB = 0;
    unsigned short ballA = pair->ballA, ballB = pair->partB;
    unsigned short matrixA = a->unk50[ballA], matrixB = b->unk50[ballB];
    char *surfaceA = HitSurface(*a, a->unk58, elementA);
    char *surfaceB = HitSurface(*b, b->unk58, elementB);
    D_002C7790.unk0 = point;
    D_002C7790.depth = 0.0f;
    if (stateA->unk8) {
        D_0032F170 = *stateA;
        LinkedItem *item = b->item;
        D_002C7790.unk10 = normal;
        D_002C7790.owner = item->owner;
        D_002C7790.unk2C = surfaceB;
        D_002C7790.unk30 = surfaceA;
        D_002C7790.unk34 = matrixB;
        D_002C7790.unk36 = matrixA;
        D_002C7790.server = static_cast<BallHullItem *>(item)->server;
        D_002C7790.unk38 = b->unk54[ballB];
        countA = stateA->unk8() != COLLISION_CONTINUE;
    }
    if (stateB->unk8) {
        Quadword zero = ZeroVector();
        D_0032F170 = *stateB;
        LinkedItem *item = a->item;
        // The zero vector is made before the state is copied, and the normal is read
        // back only after the item.
        GAME_ASSERT();
        D_002C7790.unk10.q = ReverseNormal(zero, normal.q);
        D_002C7790.owner = item->owner;
        D_002C7790.unk2C = surfaceA;
        D_002C7790.unk30 = surfaceB;
        D_002C7790.unk34 = matrixA;
        D_002C7790.unk36 = matrixB;
        D_002C7790.server = static_cast<BallHullItem *>(item)->server;
        D_002C7790.unk38 = a->unk54[ballA];
        countB = stateB->unk8() != COLLISION_CONTINUE;
    }
    return countA + countB;
}

// Fill in the rest of the hit and call the ball's callback. The part is the other shape.
static inline int ReportBallHit(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                                HullPair *pair) {
    D_002C7790.owner = b->item->owner;
    D_002C7790.unk2C = HullSurface(*b, b->unk70, pair->elementB);
    D_002C7790.unk30 = HitSurface(*a, a->unk58, pair->elementA);
    D_002C7790.unk34 = b->unk64[pair->partB];
    D_002C7790.unk36 = a->unk50[pair->ballA];
    D_002C7790.server = static_cast<BallHullItem *>(b->item)->server;
    D_002C7790.unk38 = b->unk68[pair->partB];
    return stateA->unk8() != COLLISION_CONTINUE;
}

// The same for the part's callback, with the ball as the other shape.
static inline int ReportPartHit(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateB,
                                HullPair *pair) {
    D_002C7790.owner = a->item->owner;
    D_002C7790.unk2C = HitSurface(*a, a->unk58, pair->elementA);
    D_002C7790.unk30 = HullSurface(*b, b->unk70, pair->elementB);
    D_002C7790.unk34 = a->unk50[pair->ballA];
    D_002C7790.unk36 = b->unk64[pair->partB];
    D_002C7790.server = static_cast<BallHullItem *>(a->item)->server;
    D_002C7790.unk38 = a->unk54[pair->ballA];
    return stateB->unk8() != COLLISION_CONTINUE;
}

// Report a ball and a part with one element in the same way. The depth is the pair's t,
// or 0 below 2. Here the whole hit is written for each callback. The first surface
// lookup of each block is padded at 0013C800 and 0013C968, and the joins after the
// ball's at 0013C858 and 0013C988. The join after the part's at 0013C81C is not.
extern "C" int func_0013C6A0(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair) {
    float depth = pair->t;
    if (depth < 2.0f) {
        depth = 0.0f;
    }
    Vector ball = a->unk88[pair->elementA];
    Vector other = b->unk8C[pair->elementB];
    Vector normal, point;
    point.q = BallContact(normal, ball.q, other.q);
    int countA = 0, countB = 0;
    if (stateA->unk8) {
        D_0032F170 = *stateA;
        D_002C7790.unk0 = point;
        D_002C7790.unk10 = normal;
        D_002C7790.depth = depth;
        countA = ReportBallHit(a, b, stateA, pair);
    }
    if (stateB->unk8) {
        D_0032F170 = *stateB;
        // Without the reference, the item is read before the normal is stored and its
        // owner before the depth.
        CollisionHit &hit = D_002C7790;
        hit.unk0 = point;
        hit.unk10.q = ReverseNormal(ZeroVector(), normal.q);
        hit.depth = depth;
        countB = ReportPartHit(a, b, stateB, pair);
    }
    return countA + countB;
}

// Take over the centre, normal and depth that a segment test reported.
static inline void ReadContact(Vector &centre, Vector &normal, float &depth) {
    centre = D_002C7790.unk0;
    normal = D_002C7790.unk10;
    depth = D_002C7790.depth;
}

// The signed distance from the plane to the ball's lowest point along the plane's normal.
static inline float PlaneDistance(const Vector &centre, Quadword plane, float radius) {
    Quadword distance = PackedDot4(centre.q, plane);
    // Both partial sums are stored before the radius enters VU0.
    GAME_ASSERT();
    return GetX(SubtractXFromX(distance, PackX(radius)));
}

// Whether the ball's contact with the plane of the normal lies outside another plane, at
// the given distance from the ball.
static inline bool IsContactOutside(Quadword normal, Quadword plane, float radius,
                                    float distance) {
    Quadword dot = SumXYZ(Multiply(normal, plane));
    // The sum finishes before 1 is loaded.
    GAME_ASSERT();
    float limit = GetX(ScaleX(SubtractXFromX(dot, PackX(1.0f)), PackX(radius)));
    // The result is set to 1 only after the comparison. Without this assert it is set
    // before the multiplication by the radius.
    GAME_ASSERT();
    return limit < distance;
}

// Report a ball and a part with several planes, for the plane that the pair names, and return
// how many callbacks did not ask to continue. The depth is the pair's t, or 0 below -2, where
// func_0013C6A0 has 2. A ball outside another plane is not reported. If the contact is outside
// others, the ball should touch an edge or a corner instead. A segment test looks for that
// with the first one or two, and its hit would replace the contact and the depth. But its
// displacement is always 0. Run in an interpreter with that, both of the original's tests
// return 0 for starts inside, on and outside a unit sphere or cylinder. So these contacts are
// probably never reported.
// The asserts in the two cases pad the shared return at 0013CC68 and the read-back of the hit
// at 0013CCE0. Those in the plane tests pad the join at 0013CBB8, and the one in HitSurface
// the joins at 0013CE00 and 0013CF28.
extern "C" int func_0013CA50(Class_002BDC50 *a, Class_002BDC50 *b, BallHullState *stateA,
                             BallHullState *stateB, HullPair *pair) {
    Quadword ball = a->unk88[pair->elementA].q;
    float radius = GetW(ball);
    Vector start;
    start.q = WithUnitW(ball);
    // The start and the radius are ready before the plane's index is read.
    GAME_ASSERT();
    Vector normal = b->unk8C[pair->elementB];
    normal.q = ClearW(normal.q);
    // The cleared normal is stored before t is read, and the join after the depth is
    // padded at 0013CB00.
    GAME_ASSERT();
    float depth = pair->t;
    // An edge or a corner replaces this centre. The loop needs a copy of its own. With
    // centre there, the code loads the start twice before the loop, and with start there,
    // once more on each pass.
    Vector centre = start;
    const Vector tested = centre;
    if (depth < -2.0f) {
        depth = 0.0f;
    }

    int outside[2];
    int count = 0;
    unsigned short element = pair->firstB;
    for (int i = 0; i < b->unk60[pair->partB]; i++, element++) {
        if (element == pair->elementB) {
            continue;
        }
        Quadword plane = b->unk8C[element].q;
        float distance = PlaneDistance(tested, plane, radius);
        if (distance > 0.0f) {
            return 0;
        }
        if (IsContactOutside(normal.q, plane, radius, distance) && count < 2) {
            outside[count++] = element;
        }
    }

    if (count == 1) {
        Vector edge, direction;
        Vector own = b->unk8C[pair->elementB];
        Vector other = b->unk8C[outside[0]];
        // Both planes are loaded before the addresses of the results are formed.
        GAME_ASSERT();
        if (!func_0013CFF0(own, other, &edge, &direction)) {
            return 0;
        }
        Vector displacement;
        displacement.q = ZeroVector();
        if (!func_0013D458(start, displacement, edge, direction, radius, 1)) {
            return 0;
        }
        ReadContact(centre, normal, depth);
    } else if (count == 2) {
        Vector corner;
        Vector own = b->unk8C[pair->elementB];
        Vector other = b->unk8C[outside[0]];
        Vector third = b->unk8C[outside[1]];
        // The third plane's address is formed before the address of the result.
        GAME_ASSERT();
        if (!func_0013D268(own, other, third, &corner)) {
            return 0;
        }
        Vector displacement;
        displacement.q = ZeroVector();
        if (!func_0013D328(start, displacement, corner, radius, 1)) {
            return 0;
        }
        ReadContact(centre, normal, depth);
    }

    Vector point;
    point.q = Subtract(centre.q, MultiplyRowX(normal, PackX(radius)));
    // The point is stored before the first count is cleared.
    GAME_ASSERT();
    int countA = 0, countB = 0;
    if (stateA->unk8) {
        D_0032F170 = *stateA;
        D_002C7790.unk0 = point;
        D_002C7790.unk10 = normal;
        D_002C7790.depth = depth;
        countA = ReportBallHit(a, b, stateA, pair);
    }
    if (stateB->unk8) {
        Quadword zero = ZeroVector();
        D_0032F170 = *stateB;
        // Without the reference, the item is read before the normal is stored and its
        // owner before the depth, as in func_0013C6A0.
        CollisionHit &hit = D_002C7790;
        hit.unk0 = point;
        // The point is stored before the normal is read back.
        GAME_ASSERT();
        hit.unk10.q = ReverseNormal(zero, normal.q);
        hit.depth = depth;
        countB = ReportPartHit(a, b, stateB, pair);
    }
    return countA + countB;
}

// Whether the z component of the line's direction is the largest and not close to 0.
static inline bool IsLargestZ(Quadword squares) {
    float z = GetZ(squares);
    return z > GetY(squares) && z > GetX(squares) && z > BALL_HULL_INTERSECTION_EPSILON;
}

// The same for y, once z is ruled out.
static inline bool IsLargestY(Quadword squares) {
    float y = GetY(squares);
    return y > GetX(squares) && y > BALL_HULL_INTERSECTION_EPSILON;
}

// Find a point and the unit direction of the line where two planes meet. The largest
// component of the direction is the divisor, and that coordinate of the point is 0.
// Returns 0 for planes that are parallel or nearly so. The direction is then not a unit
// vector, and the point is untouched. The join after the three cases is padded at 0013D218
// and the exit at 0013D260. MultiplyRowX and NormalizeDirection have the asserts.
extern "C" int func_0013CFF0(Vector a, Vector b, Vector *point, Vector *direction) {
    direction->q = Cross(a, b);
    Quadword squares = Multiply(direction->q, direction->q);
    if (IsLargestZ(squares)) {
        float x = GetY(SubtractYFromY(MultiplyYByW(a.q, b.q), MultiplyYByW(b.q, a.q)));
        float y = GetX(SubtractXFromX(MultiplyXByW(b.q, a.q), MultiplyXByW(a.q, b.q)));
        Vector packed;
        PackFloats(packed.q, x, y, 0.0f);
        *point = packed;
        point->q = MultiplyRowX(*point, PackX(1.0f / GetZ(direction->q)));
    } else if (IsLargestY(squares)) {
        // The other two cases take a plane as the points p with dot(plane, p) + w = 0.
        // For that, both signs are wrong here.
        float x = GetZ(SubtractZFromZ(MultiplyZByW(a.q, b.q), MultiplyZByW(b.q, a.q)));
        float z = GetX(SubtractXFromX(MultiplyXByW(b.q, a.q), MultiplyXByW(a.q, b.q)));
        Vector packed;
        PackFloats(packed.q, x, 0.0f, z);
        *point = packed;
        point->q = MultiplyRowX(*point, PackX(1.0f / GetY(direction->q)));
    } else if (GetX(squares) > BALL_HULL_INTERSECTION_EPSILON) {
        float y = GetZ(SubtractZFromZ(MultiplyZByW(a.q, b.q), MultiplyZByW(b.q, a.q)));
        float z = GetY(SubtractYFromY(MultiplyYByW(b.q, a.q), MultiplyYByW(a.q, b.q)));
        Vector packed;
        PackFloats(packed.q, 0.0f, y, z);
        *point = packed;
        point->q = MultiplyRowX(*point, PackX(1.0f / GetX(direction->q)));
    } else {
        return 0;
    }
    point->q = WithUnitW(point->q);
    *direction = NormalizeDirection(*direction);
    return 1;
}

// Find the point where three planes meet, on the line of the first two. Returns 0,
// with the point untouched, if the first two are parallel or the third is parallel to
// their line, or nearly so.
extern "C" int func_0013D268(Vector a, Vector b, Vector c, Vector *point) {
    Vector origin, direction;
    // The output pointer is saved before the third plane goes on the stack.
    GAME_ASSERT();
    if (func_0013CFF0(a, b, &origin, &direction)) {
        float den = Dot(direction.q, c.q);
        if (__builtin_fabsf(den) < BALL_HULL_INTERSECTION_EPSILON) {
            return 0;
        }
        Quadword dot = SumXYZ(Multiply(origin.q, c.q));
        // With planes as in func_0013CFF0, this should be the sum of w and the product.
        float t = GetW(SubtractXFromW(c.q, dot)) / den;
        point->q = Subtract(origin.q, ScaleVector(direction.q, PackX(t)));
        return 1;
    }
    // The exit after the failed line test is padded at 0013D318.
    GAME_ASSERT();
    return 0;
}

// Return the difference by value. The sphere test copies it before squaring it.
static inline Vector SegmentOffset(const Vector &start, const Vector &centre) {
    Vector delta;
    delta.q = Difference(start, centre);
    return delta;
}

// Both segment tests write the point twice before using it to compute the normal.
static inline void SetSegmentPoint(CollisionHit &hit, Quadword start, Quadword displacement,
                                   float t) {
    Quadword scale = PackX(t);
    // The hit address is complete before t enters VU0. Without this assert it starts
    // after that.
    GAME_ASSERT();
    hit.unk0.q = Add(start, ScaleVector(displacement, scale));
    // The first store precedes setting w, the second precedes the subtraction.
    GAME_ASSERT();
    hit.unk0.q = WithUnitW(hit.unk0.q);
    GAME_ASSERT();
}

// Test where a segment enters a sphere. A start inside the sphere is a miss. A hit
// always stores the parameter as the depth. The point and the normal are optional.
extern "C" int func_0013D328(Vector start, Vector displacement, Vector centre,
                             float radius, int report) {
    Vector delta = SegmentOffset(start, centre);
    // The square uses the subtraction result and the later dot uses its copy.
    GAME_ASSERT();
    float c = Dot(delta.q, delta.q) - radius * radius;
    if (c < 0.0f) {
        return 0;
    }
    float a = Dot(displacement.q, displacement.q);
    float b = Dot(displacement.q, delta.q);
    float disc = b * b - a * c;
    if (disc < 0.0f) {
        return 0;
    }
    float t = (-b - SquareRoot(disc)) / a;
    if (t < 0.0f || t > 1.0f) {
        return 0;
    }
    if (report) {
        CollisionHit &hit = D_002C7790;
        SetSegmentPoint(hit, start.q, displacement.q, t);
        Vector normal;
        normal.q = Subtract(hit.unk0.q, centre.q);
        HullNormal(hit.unk10, normal);
        // The depth address is formed in the delay slot and again after the normal store.
        GAME_ASSERT();
    }
    D_002C7790.depth = t;
    return 1;
}

// Test where a segment enters the infinite cylinder about an axis, and store a hit as
// func_0013D328 does. A segment nearly parallel to the axis is a miss, and so is one
// without length. The code needs an axis of length 1.
extern "C" int func_0013D458(Vector start, Vector displacement, Vector point, Vector axis,
                             float radius, int report) {
    Vector n;
    n.q = Cross(displacement, axis);
    float length = SquareRoot(Dot(n.q, n.q));
    if (length < BALL_HULL_INTERSECTION_EPSILON) {
        return 0;
    }
    Vector delta;
    delta.q = Difference(start, point);
    // The subtraction comes before loading 1 for the reciprocal.
    GAME_ASSERT();
    n.q = MultiplyRowX(n, PackX(1.0f / length));
    // The scaled normal is stored before the distance product.
    GAME_ASSERT();
    float d = GetX(AbsoluteVector(SumXYZ(Multiply(delta.q, n.q))));
    if (d > radius) {
        return 0;
    }
    Quadword cross = Cross(delta, axis);
    Quadword product = Multiply(cross, n.q);
    // The sum finishes before the cross product for the offset starts.
    GAME_ASSERT();
    float t = GetX(NegativeX(SumXYZ(product))) / length;
    Vector offset;
    offset.q = Cross(n, axis);
    // The result is lost, although the code computes and stores it. The product below
    // uses the offset as it is.
    NormalizeDirection(offset);
    float s = __builtin_fabsf(SquareRoot(radius * radius - d * d) /
                              Dot(displacement.q, offset.q));
    t -= s;
    if (t < 0.0f || t > 1.0f) {
        return 0;
    }
    if (report) {
        CollisionHit &hit = D_002C7790;
        SetSegmentPoint(hit, start.q, displacement.q, t);
        Vector rel, tangent, normal;
        rel.q = Difference(hit.unk0, point);
        tangent.q = Cross(rel, axis);
        normal.q = Cross(axis, tangent);
        HullNormal(hit.unk10, normal);
        // The depth address is formed in the delay slot and again after the normal store.
        GAME_ASSERT();
    }
    D_002C7790.depth = t;
    return 1;
}
