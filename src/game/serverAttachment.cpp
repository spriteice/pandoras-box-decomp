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

// Bring the world matrices up to date once the context's matrix has changed.
// Start from the matrix that index selects and mark its number as current.
// func_00138108 finishes the work if that element has a parent.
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
            func_00138108(this, worlds, &product);
        } else {
            worlds[index] = product;
        }
        serial = next;
    }
}
