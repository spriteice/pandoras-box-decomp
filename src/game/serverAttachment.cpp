#include "game/contextServer.h"
#include "game/wadContext.h"

// Take the arrays of the type 4 record and allocate the matrices, plus one value
// for each element if the record asks for them. The allocations use the record's
// whole count, the loops the halfword stored here.
ServerAttachment::ServerAttachment(ServerContext *owner, ContextHeader *header) {
    SetIdentity(matrix);
    context = owner;
    record = static_cast<AttachmentRecord *>(header);
    elements = record->elements.data;
    unsigned int count = record->elements.count;
    length = count;
    matrices = static_cast<Matrix *>(AllocateAligned(count * sizeof(Matrix), sizeof(Matrix)));

    values = 0;
    if (record->unk40 & 1) {
        values = static_cast<int *>(AllocateAligned(record->elements.count * sizeof(int), 8));
        for (unsigned int i = 0; i < length; i++) {
            values[i] = 1;
        }
    }

    serial = 0;
    // The original loads the whole word and stores its low half.
    unsigned int number = record->unk3C;
    index = number;
    const unsigned int limit = ATTACHMENT_FLAG_WORDS * FLAG_WORD_BITS;
    unsigned int bits = length;
    if (bits > limit) {
        bits = limit;
    }
    flagWords = (bits - 1) / FLAG_WORD_BITS + 1;

    AttachmentSource *source = record->pose;
    pose = source;
    angles = source->Angles();
    scale = source->Scales();
    position = source->Positions();
    unk9C = source->Array2C();
    for (unsigned int i = 0; i < flagWords; i++) {
        numberFlags[i] = ~0U;
    }
    nodes = 0;
    worlds = 0;
    flags = 0;
}

// Free only the three arrays owned by the attachment.
ServerAttachment::~ServerAttachment() {
    if (worlds) {
        func_0013DB98(worlds);
    }
    if (values) {
        func_0013DB98(values);
    }
    if (matrices) {
        func_0013DB98(matrices);
    }
}

// Allocate values on the context's wad heap and initialise each to one.
void ServerAttachment::func_001364F0() {
    func_0013E158(ContextServerOf(context)->wad->unk74);
    values = static_cast<int *>(AllocateAligned(record->elements.count * sizeof(int), 8));
    func_0013E180();
    for (unsigned int i = 0; i < length; i++) {
        values[i] = 1;
    }
}

// Bind the values to the nodes of kind 6 and hand the attachment to those of
// kind 0, which then set flag 2. The padded loop tail shows the assert.
void ServerAttachment::func_001365A8(ServerItem3 *item) {
    int found = 0;
    nodes = item;
    for (RenderLink *link = item->head.next; link != &item->head; link = link->next) {
        AttachmentNodeBase *node = static_cast<AttachmentNodeBase *>(link);
        switch (node->kind) {
        case 6:
            if (values) {
                static_cast<AttachmentNode *>(node)->Bind(values, length);
                AttachmentGroup *group = static_cast<AttachmentGroup *>(node->groups.next);
                static_cast<Class_002BFA28 *>(group->head.next)->Slot2(-0.166667f, 0.0f);
            }
            break;
        case 0:
            GAME_ASSERT();
            found = 1;
            func_00111168(node, this);
            break;
        }
    }
    flags |= 1;
    if (found) {
        flags |= 2;
    }
}

// Without a pose, build the first matrix from its angles, scale and position.
// Otherwise copy all the matrices of the pose. The padded start of the copy
// shows the assert.
void ServerAttachment::func_00136728() {
    if (!pose) {
        Matrix &m = *matrices;
        SetRotationRows(m, *angles);
        ScaleAxes(m, *scale);
        m.w = *position;
        GAME_ASSERT();
    } else {
        unsigned int count = length;
        Matrix *source = pose->matrices;
        Matrix *dest = matrices;
        for (unsigned int i = 0; i < count; i++) {
            dest[i] = source[i];
        }
    }
    ++D_0029BDF8;
    serial = 0;
}

// Replace the axes of a matrix given by its four rows, scaled by the length of
// the old x axis. Flag 0x4000 resets them to the identity. Flag 0x2000 turns x
// at right angles to y and the translation and rebuilds the others from it.
extern "C" void func_00136870(Vector *x, Vector *y, Vector *z, Vector *w, unsigned int flags) {
    float scale = Length(*x);
    if (flags & 0x4000) {
        Quadword diagonal = PackX(scale);
        Quadword zero = ZeroVector();
        x->q = AddToX(zero, diagonal);
        y->q = AddToY(zero, diagonal);
        z->q = AddToZ(zero, diagonal);
    }
    if (flags & 0x2000) {
        Vector side;
        side.q = Cross(*y, *w);
        Matrix m(side, *y, *z, *w);
        m = func_00185270(m);
        Quadword factor = PackX(scale);
        x->q = ScaleRow(m.x, factor);
        y->q = ScaleRow(m.y, factor);
        z->q = ScaleRow(m.z, factor);
    }
}

// Bring the world matrices up to date once the context's matrix has changed.
// Start from the matrix that index selects and mark its number as current.
// func_00138108 finishes the work if that element has children.
void ServerAttachment::func_00136990(unsigned long next) {
    ServerContext *owner = context;
    if (!worlds) {
        func_0013E158(ContextServerOf(owner)->wad->unk74);
        worlds = static_cast<Matrix *>(AllocateAligned(length * sizeof(Matrix), sizeof(Vector)));
        func_0013E180();
    }
    const Matrix &world = owner->World();
    if (serial < owner->serial) {
        Matrix product = Multiply(world, Own());
        for (unsigned int i = 0; i < flagWords; i++) {
            numberFlags[i] = 0;
        }
        SetNumberFlag(index);
        if (elements[index].unk4 >= 0) {
            func_00138108(worlds, product);
        } else {
            worlds[index] = product;
        }
        serial = next;
    }
}

// Return the world matrix of one element without the cache. Follow the parents
// up to element 0, whose own matrix is left out, then apply the attachment and
// its context.
Matrix ServerAttachment::func_00136BD8(int number) {
    ServerContext *owner = context;
    Matrix m;
    SetIdentity(m);
    Matrix *base = matrices;
    AttachmentElement *table = elements;
    while (number > 0) {
        m = Multiply(base[number], m);
        number = table[number].unk8;
    }
    Matrix own = Apply(m);
    return Multiply(owner->World(), own);
}

// Multiply each row by the cached parent.
static inline void BuildWorld(Matrix &world, const Matrix &local,
                             Quadword px, Quadword py, Quadword pz, Quadword pw) {
    world.x.q = MultiplyRow(px, py, pz, pw, local.x.q);
    world.y.q = MultiplyRow(px, py, pz, pw, local.y.q);
    world.z.q = MultiplyRow(px, py, pz, pw, local.z.q);
    world.w.q = MultiplyRow(px, py, pz, pw, local.w.q);
}

// Both walks apply the element flags before copying the result.
static inline void AdjustWorld(Matrix &world, unsigned int flags) {
    if (flags & 0x6000) {
        func_00136870(&world.x, &world.y, &world.z, &world.w, flags);
    }
}

// Walk from the first child of the root, skipping elements over the limit
// and those whose parents have no world matrix yet.
void ServerAttachment::func_00136E48(Matrix *out, const Matrix &root, float limit) {
    AttachmentElement *table = elements;
    Matrix *base = matrices;
    Quadword px = root.x.q, py = root.y.q, pz = root.z.q, pw = root.w.q;
    // Only the instruction order shows the assert after loading the root.
    GAME_ASSERT();
    out[0].x.q = px;
    out[0].y.q = py;
    out[0].z.q = pz;
    out[0].w.q = pw;
    int i = table[0].unk4;
    if (i < 0) {
        return;
    }

    int last = 0;
    int computed = -2;
    Matrix world;
    int count = length;
    for (; i < count; i++) {
        const AttachmentElement &element = table[i];
        int parent = element.unk8;
        if (!NumberFlag(parent) || limit < element.unkC) {
            continue;
        }
        if (parent != last) {
            if (parent == computed) {
                px = world.x.q;
                py = world.y.q;
                pz = world.z.q;
                pw = world.w.q;
            } else {
                px = out[parent].x.q;
                py = out[parent].y.q;
                pz = out[parent].z.q;
                pw = out[parent].w.q;
            }
            last = parent;
        }

        BuildWorld(world, base[i], px, py, pz, pw);
        computed = i;
        AdjustWorld(world, element.unk0);
        out[i] = world;
        SetNumberFlag(i);
    }
}

// Rebuild the subtree starting at first, stopping at end or when the
// parent index leads back outside the subtree.
void ServerAttachment::func_00137098(int first, int end) {
    if (first < 0) {
        return;
    }

    Matrix *base = matrices;
    Matrix *all = worlds;
    AttachmentElement *table = elements;
    int last = table[first].unk8;
    const Matrix &start = all[last];
    Quadword px = start.x.q, py = start.y.q, pz = start.z.q, pw = start.w.q;
    // Only the instruction order shows the assert after loading the parent.
    GAME_ASSERT();
    int count = end == -1 ? length : end;
    Matrix world;
    for (int i = first; i < count; i++) {
        const AttachmentElement &element = table[i];
        int parent = element.unk8;
        if (parent < first && i > first) {
            break;
        }
        if (parent != last) {
            if (parent == i - 1) {
                px = world.x.q;
                py = world.y.q;
                pz = world.z.q;
                pw = world.w.q;
            } else {
                px = all[parent].x.q;
                py = all[parent].y.q;
                pz = all[parent].z.q;
                pw = all[parent].w.q;
            }
        }

        BuildWorld(world, base[i], px, py, pz, pw);
        AdjustWorld(world, element.unk0);
        all[i] = world;
        last = parent;
    }
}

// func_00136E48 for an attachment with values. Elements whose value is zero are
// skipped too.
void ServerAttachment::func_00137290(Matrix *out, const Matrix &root, float limit) {
    AttachmentElement *table = elements;
    Matrix *base = matrices;
    int *enabled = values;
    Quadword px = root.x.q, py = root.y.q, pz = root.z.q, pw = root.w.q;
    // Only the instruction order shows the assert after loading the root.
    GAME_ASSERT();
    out[0].x.q = px;
    out[0].y.q = py;
    out[0].z.q = pz;
    out[0].w.q = pw;
    int i = table[0].unk4;
    if (i < 0) {
        return;
    }

    int computed = -2;
    int last = 0;
    Matrix world;
    int count = length;
    for (; i < count; i++) {
        const AttachmentElement &element = table[i];
        int parent = element.unk8;
        if (!NumberFlag(parent) || !enabled[i] || limit < element.unkC) {
            continue;
        }
        if (parent != last) {
            if (parent == computed) {
                px = world.x.q;
                py = world.y.q;
                pz = world.z.q;
                pw = world.w.q;
            } else {
                px = out[parent].x.q;
                py = out[parent].y.q;
                pz = out[parent].z.q;
                pw = out[parent].w.q;
            }
            last = parent;
        }

        BuildWorld(world, base[i], px, py, pz, pw);
        unsigned int elementFlags = element.unk0;
        computed = i;
        AdjustWorld(world, elementFlags);
        out[i] = world;
        SetNumberFlag(i);
    }
}

// func_00137508 loads each world matrix from memory again before it stores a
// copy. A plain assignment there reuses the rows still in registers.
static inline void CopyMatrix(Matrix &out, const Matrix &m) {
    out = m;
}

// Multiply one row by a matrix.
static inline void MultiplyRowInto(Vector &out, const Matrix &m, Quadword row) {
    out.q = MultiplyRow(m.x.q, m.y.q, m.z.q, m.w.q, row);
}

// func_00136E48 with a second array of results. There an element's world matrix
// is multiplied by its matrix at the pose's offsetC, if it has one.
void ServerAttachment::func_00137508(Matrix *out, Matrix *out2, const Matrix &root, float limit) {
    AttachmentSource *source = pose;
    unsigned int extraCount = source->count10;
    const Matrix *extra = source->MatricesC();
    unsigned int k = 0;
    ElementBitWalk walk(source);
    int next = walk.Next(source);
    Matrix *base = matrices;
    AttachmentElement *table = elements;
    Matrix world;
    Quadword px = root.x.q, py = root.y.q, pz = root.z.q, pw = root.w.q;
    // Only the instruction order shows the assert after loading the root.
    GAME_ASSERT();
    out[0].x.q = px;
    out[0].y.q = py;
    out[0].z.q = pz;
    out[0].w.q = pw;
    if (next == 0) {
        BuildWorld(world, extra[0], px, py, pz, pw);
        k = 1;
        out2[0] = world;
        if (k < extraCount) {
            next = walk.Next(source);
        }
    } else {
        out2[0].x.q = px;
        out2[0].y.q = py;
        out2[0].z.q = pz;
        out2[0].w.q = pw;
    }
    int i = table[0].unk4;
    if (i < 0) {
        return;
    }

    int computed = -2;
    int last = 0;
    int count = length;
    for (; i < count; i++) {
        const AttachmentElement &element = table[i];
        int parent = element.unk8;
        if (!NumberFlag(parent) || limit < element.unkC) {
            // The walk passes the matrix of a skipped element.
            if (i == next) {
                k++;
                if (k < extraCount) {
                    next = walk.Next(source);
                }
            }
            continue;
        }
        if (parent != last) {
            if (parent == computed) {
                px = world.x.q;
                py = world.y.q;
                pz = world.z.q;
                pw = world.w.q;
            } else {
                px = out[parent].x.q;
                py = out[parent].y.q;
                pz = out[parent].z.q;
                pw = out[parent].w.q;
            }
            last = parent;
        }

        world.x.q = MultiplyRow(px, py, pz, pw, base[i].x.q);
        world.y.q = MultiplyRow(px, py, pz, pw, base[i].y.q);
        world.z.q = MultiplyRow(px, py, pz, pw, base[i].z.q);
        world.w.q = MultiplyRow(px, py, pz, pw, base[i].w.q);
        unsigned int elementFlags = element.unk0;
        computed = i;
        AdjustWorld(world, elementFlags);
        CopyMatrix(out[i], world);
        SetNumberFlag(i);
        if (i == next) {
            MultiplyRowInto(out2[i].x, world, extra[k].x.q);
            MultiplyRowInto(out2[i].y, world, extra[k].y.q);
            MultiplyRowInto(out2[i].z, world, extra[k].z.q);
            MultiplyRowInto(out2[i].w, world, extra[k].w.q);
            k++;
            if (k < extraCount) {
                next = walk.Next(source);
            }
        } else {
            CopyMatrix(out2[i], world);
        }
    }
}

// Build the world matrices of all elements for the cache, given the root's. An
// element's number becomes current only if its parent's is and its value is not
// zero. Without values every number does.
void ServerAttachment::func_00138108(Matrix *out, const Matrix &root) {
    AttachmentElement *table = elements;
    Matrix *base = matrices;
    int *enabled = values;
    Quadword px = root.x.q, py = root.y.q, pz = root.z.q, pw = root.w.q;
    // Only the instruction order shows the assert after loading the root.
    GAME_ASSERT();
    out[0].x.q = px;
    out[0].y.q = py;
    out[0].z.q = pz;
    out[0].w.q = pw;
    int i = table[0].unk4;
    int last = 0;
    int count = length;
    if (i < 0) {
        return;
    }

    Matrix world;
    for (; i < count; i++) {
        const AttachmentElement &element = table[i];
        int parent = element.unk8;
        if (parent != last) {
            if (parent == i - 1) {
                px = world.x.q;
                py = world.y.q;
                pz = world.z.q;
                pw = world.w.q;
            } else {
                px = out[parent].x.q;
                py = out[parent].y.q;
                pz = out[parent].z.q;
                pw = out[parent].w.q;
            }
        }
        BuildWorld(world, base[i], px, py, pz, pw);
        AdjustWorld(world, element.unk0);
        out[i] = world;
        last = parent;
        if (!enabled || (NumberFlag(parent) && enabled[i])) {
            SetNumberFlag(i);
        }
    }
}

// The number of the element with the given name hash, or -1.
int ServerAttachment::func_00138360(unsigned int hash) const {
    unsigned int *hashes = record->hashes;
    for (int i = 0; i < length; i++) {
        if (hashes[i] == hash) {
            return i;
        }
    }
    return -1;
}

// Clamp a scalar to the given interval.
static inline float Clamp(float value, float low, float high) {
    return (value >? low) <? high;
}

// Test the bone from a parent to one element. If it is nearer to the point than
// the best one so far, replace the best point, which carries its distance in w,
// and the bone's direction. The original clamps the projection to 0 and 1
// before it multiplies by the length.
int ServerAttachment::func_001383A8(Vector point, int number, int parent, Vector *best, Vector *direction) {
    if (NumberFlag(number)) {
        Quadword start = worlds[parent].w.q;
        Vector bone;
        bone.q = Subtract(worlds[number].w.q, start);
        float length = Normalize(bone);
        // Only the instruction order shows the assert. The unit direction
        // is stored before subtracting the parent from the point.
        GAME_ASSERT();
        float projection = Dot(bone.q, Subtract(point.q, start));
        float along = Clamp(projection, 0.0f, 1.0f) * length;
        Vector nearest;
        nearest.q = Add(start, MultiplyRowX(bone, PackX(along)));

        Quadword delta = Subtract(nearest.q, point.q);
        float distance = SquareRoot(Dot(delta, delta));
        int closer = distance < GetW(best->q);
        if (closer) {
            *best = nearest;
            SetW(*best, distance);
            *direction = bone;
            return 1;
        }
    }
    return 0;
}

// Test the bones below one element, down to the given depth. Return the parent
// end of the nearest, or -1 if none is nearer than the best point.
int ServerAttachment::func_001384E8(Vector point, int number, int depth, Vector *best, Vector *direction) {
    int result = -1;
    int child = elements[number].unk4;
    if (depth > 0) {
        while (child != -1) {
            if (func_001383A8(point, child, number, best, direction)) {
                result = number;
            }
            int found = func_001384E8(point, child, depth - 1, best, direction);
            if (found != -1) {
                result = found;
            }
            child = elements[child].unk6;
        }
    }
    return result;
}

// Find the bone nearest to a point, up to depth levels above and below one
// element. Return the bone's parent end, or the element itself if there is none.
int ServerAttachment::func_001385D8(Vector point, int number, int depth, Vector *best, Vector *direction) {
    // Only the order of the register saves and argument copies shows the assert.
    GAME_ASSERT();
    *best = point;
    SetW(*best, 1.0e32f);

    int current = number;
    int steps = depth;
    int result = number;
    while (steps >= 0 && current != index) {
        int parent = elements[current].unk8;
        // The assert aligns the branch target for a missing parent.
        GAME_ASSERT();
        if (parent != -1) {
            if (func_001383A8(point, current, parent, best, direction)) {
                result = parent;
            }
            steps--;
            current = parent;
        } else {
            steps = -1;
        }
    }

    int found = func_001384E8(point, number, depth, best, direction);
    if (found != -1) {
        return found;
    }
    return result;
}
