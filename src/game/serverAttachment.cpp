#include "game/contextServer.h"
#include "game/wadContext.h"

// Copy the type 4 record's array pointers and allocate the working matrices.
// Allocation uses the full count, but the loops use the stored halfword.
ServerAttachment::ServerAttachment(ServerContext *owner, ContextHeader *header) {
    SetIdentity(matrix);
    context = owner;
    record = static_cast<AttachmentRecord *>(header);
    elements = record->elements.data;
    unsigned int count = record->elements.count;
    length = count;
    unsigned int size = count * sizeof(Matrix);
    matrices = (Matrix *)func_0013DC78(func_0013E090(), size, sizeof(Matrix));

    values = 0;
    if (record->unk40 & 1) {
        unsigned int bytes = record->elements.count * sizeof(int);
        values = (int *)func_0013DC78(func_0013E090(), bytes, 8);
        for (unsigned int i = 0; i < length; i++) {
            values[i] = 1;
        }
    }

    serial = 0;
    unsigned int number = record->unk3C;
    index = number;
    const unsigned int limit = ATTACHMENT_FLAG_WORDS * FLAG_WORD_BITS;
    unsigned int bits = length;
    bits = bits <= limit ? bits : limit;
    flagWords = (bits - 1) / FLAG_WORD_BITS + 1;

    AttachmentSource *initial = record->pose;
    angles = initial->Angles();
    scale = initial->Scales();
    position = initial->Positions();
    unk9C = initial->Array2C();
    pose = initial;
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
    unsigned int size = record->elements.count * sizeof(int);
    values = (int *)func_0013DC78(func_0013E090(), size, 8);
    func_0013E180();
    for (unsigned int i = 0; i < length; i++) {
        values[i] = 1;
    }
}

// Bind the values to kind 6 nodes and remember whether any kind 0 node
// took the attachment. The padded loop tail shows the assert.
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

// Build a single matrix from the component arrays or copy all pose matrices.
// The padded start of the copy path shows the assert.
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

// Refresh the selected world matrix when the context has advanced. The
// assert in ServerOf aligns the join after allocating the array.
void ServerAttachment::func_00136990(unsigned long next) {
    ServerContext *owner = context;
    if (!worlds) {
        func_0013E158(ContextServerOf(owner)->wad->unk74);
        unsigned int size = length * sizeof(Matrix);
        worlds = (Matrix *)func_0013DC78(func_0013E090(), size, sizeof(Vector));
        func_0013E180();
    }
    const Matrix &world = owner->World();
    if (serial < owner->serial) {
        Matrix product = Multiply(world, Own());
        for (unsigned int i = 0; i < flagWords; i++) {
            numberFlags[i] = 0;
        }
        numberFlags[index / FLAG_WORD_BITS] |= 1U << (index % FLAG_WORD_BITS);
        unsigned int number = index;
        if (elements[number].unk4 >= 0) {
            func_00138108(this, worlds, &product);
        } else {
            worlds[number] = product;
        }
        serial = next;
    }
}
