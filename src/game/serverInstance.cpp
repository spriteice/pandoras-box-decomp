#include "game/instanceHeader.h"
#include "game/serverContext.h"

inline void *operator new(unsigned int size, Heap *heap, unsigned int align) {
    return func_0013DC78(heap, size, align);
}

// Store only the parts that differ from identity. The padded full-matrix
// branch and return show the asserts after allocation. For the translation
// only the instruction order shows it. The basis array runs three empty
// FileRow constructors before the basis copy.
extern "C" unsigned int func_0012FA08(const FileMatrix *m) {
    bool identityBasis =
        m->x.x == 1 && m->x.y == 0 && m->x.z == 0 && m->x.w == 0 &&
        m->y.x == 0 && m->y.y == 1 && m->y.z == 0 && m->y.w == 0 &&
        m->z.x == 0 && m->z.y == 0 && m->z.z == 1 && m->z.w == 0;
    bool identityW = m->w.x == 0 && m->w.y == 0 && m->w.z == 0 && m->w.w == 1;

    if (identityBasis) {
        if (identityW) {
            return MATRIX_IDENTITY;
        }
        FileRow *translation = new (func_0013E090(), sizeof(Vector)) FileRow;
        GAME_ASSERT();
        *translation = m->w;
        return (unsigned int)translation | MATRIX_TRANSLATION;
    } else if (identityW) {
        FileBasis *basis = new (func_0013E090(), sizeof(Vector)) FileBasis;
        GAME_ASSERT();
        *basis = *(const FileBasis *)m;
        return (unsigned int)basis | MATRIX_BASIS;
    } else {
        FileMatrix *full = new (func_0013E090(), sizeof(Vector)) FileMatrix;
        GAME_ASSERT();
        *full = *m;
        return (unsigned int)full | MATRIX_FULL;
    }
}

// Supply the omitted rows from identity, then copy the stored rows.
extern "C" void func_0012FD28(unsigned int packed, Matrix *out) {
    unsigned int storage = packed & MATRIX_STORAGE_MASK;
    const void *data = (const void *)(packed & ~MATRIX_STORAGE_MASK);
    if (storage != MATRIX_FULL) {
        SetIdentity(*out);
    }
    switch (storage) {
    case MATRIX_IDENTITY:
        break;
    case MATRIX_TRANSLATION:
        *(FileRow *)&out->w = *(const FileRow *)data;
        break;
    case MATRIX_BASIS:
        *(FileBasis *)out = *(const FileBasis *)data;
        break;
    case MATRIX_FULL:
        *(FileMatrix *)out = *(const FileMatrix *)data;
        break;
    }
}

// Expand this header's placement.
void InstanceHeader::func_0012FEB8(Matrix *out) const {
    func_0012FD28(packed, out);
}

// Identity needs no storage.
void InstanceHeader::func_0012FED8() {
    packed = MATRIX_IDENTITY;
}

// Read the placement and pack its matrix.
InstanceHeader::InstanceHeader(const InstanceRecord *record, void *p) {
    tag = record->tag;
    unk4 = p;
    number = record->number;
    unkA = record->unkA;
    packed = func_0012FA08(&record->matrix);
}

// Start without a placement number.
InstanceHeader::InstanceHeader(unsigned int value, void *p) {
    tag = value;
    unk4 = p;
    number = -1;
    unkA = -1;
    func_0012FED8();
}

// Start at identity with a fresh serial. Only the order of the stores
// after base construction shows the assert.
ServerInstance::ServerInstance(ServerHeader *h) : HeaderItem(h) {
    GAME_ASSERT();
    number = -1;
    unk62 = -1;
    serial = 0;
    SetIdentity(matrix);
    UpdateSerial();
}

// Initialise from a saved placement. Only the order of the stores and
// argument copies before the call shows the assert.
ServerInstance::ServerInstance(InstanceHeader *h) : HeaderItem(h) {
    GAME_ASSERT();
    serial = 0;
    func_001300C8(h);
}

// Take the matrix and the number from the header. Only an instance without a
// number gets a serial.
void ServerInstance::func_001300C8(const InstanceHeader *h) {
    h->func_0012FEB8(&matrix);
    number = h->number;
    UpdateSerial();
    unk62 = h->unkA;
}

// Compute the world matrix. A number selects a transform of the context to
// apply after the instance's own.
void ServerInstance::func_00130140(Matrix *out) {
    ServerContext *context = owner;
    if (number == -1) {
        *out = matrix;
    } else {
        Matrix transform;
        func_00131618(context, number, &transform);
        *out = Multiply(transform, matrix);
    }
}

// Find the attachment's node for this instance. If no id matches, the result
// is the last node of the list. The padded target of the return after the walk
// shows the assert.
AttachmentNode *ServerInstance::func_00130240() {
    ServerContext *context = owner;
    if (context) {
        ServerAttachment *attachment = context->attached;
        if (attachment) {
            AttachmentNodes *nodes = attachment->nodes;
            if (nodes) {
                int id = unk62;
                if (id >= 0) {
                    AttachmentNode *node = 0;
                    for (ServerNodeIterator it(&nodes->head); !it.Done(); it.Advance()) {
                        node = static_cast<AttachmentNode *>(it.current);
                        if (node->id == id) {
                            break;
                        }
                    }
                    GAME_ASSERT();
                    return node;
                }
            }
        }
    }
    return 0;
}

// Test the attachment's flag for this instance's number. The flag is not
// reduced to 1. Without a number or an attachment the answer is 1.
int ServerInstance::func_001302B8() {
    int index = number;
    if (index < 0) {
        return 1;
    }
    ServerContext *context = owner;
    if (!context) {
        return 1;
    }
    if (!context->attached) {
        return 1;
    }
    return context->attached->NumberFlag(index);
}

// Start both matrices at identity.
PlacedInstance::PlacedInstance(ServerHeader *h) : ServerInstance(h) {
    SetIdentity(matrix70);
}

// Keep the second matrix at identity even with a saved placement.
PlacedInstance::PlacedInstance(InstanceHeader *h) : ServerInstance(h) {
    SetIdentity(matrix70);
}

// Bring the world matrix up to date and return whether it was recomputed. The
// number selects what the instance's own matrix is relative to: nothing (-1),
// the attachment as a whole (-2), the owner (-3) or one of the attachment's
// matrices.
bool PlacedInstance::func_001303D0(unsigned long next) {
    bool changed = false;
    ServerContext *context = owner;
    int index = number;
    if (!context) {
        index = -1;
    }
    switch (index) {
    case -1:
        if (!serial) {
            SetWorld(matrix);
        }
        break;
    case -3: {
        const Matrix &world = context->World();
        if (context->serial > serial) {
            matrix70 = Multiply(world, matrix);
            changed = true;
        }
        break;
    }
    case -2: {
        unsigned long attachedSerial = context->attached->serial;
        const Matrix &world = context->World();
        if (context->serial > serial || !attachedSerial || attachedSerial > serial) {
            ServerAttachment *attachment = context->attached;
            matrix70 = Multiply(world, attachment->Apply(matrix));
            changed = true;
        }
        break;
    }
    default: {
        ServerAttachment *attachment = context->attached;
        attachment->Update();
        const Matrix &world = attachment->worlds[index];
        if (!attachment->serial || attachment->serial > serial) {
            matrix70 = Multiply(world, matrix);
            changed = true;
        }
        break;
    }
    }
    serial = next;
    return changed;
}
