#include "game/serverContext.h"
#include "game/camera.h"
#include "game/serverItem4.h"
#include "game/soundEmitter.h"
#include "game/wadContext.h"

// A type 2 header points back to its context and may carry a type 4 header for
// the attachment. A type 4 header describes the attachment itself.
ServerContext::ServerContext(ServerHeader *h, Class_002C0620 *server)
    : ListInstance(h), unkF8(0), attached(0) {
    if (h->IsType(2)) {
        ContextHeader *sub = h->sub;
        unkF8 = h->params.unk2;
        h->context = this;
        if (sub && sub->IsType(4)) {
            attached = new (server->attachments) ServerAttachment(this, sub);
        }
    } else if (h->IsType(4)) {
        attached = new (server->attachments) ServerAttachment(this, h);
    }
    unkF4 = 0;
    unkFC = 0;
    unk108 = 0;
    unk10C = 0;
}

// Return the node list to its server. The caller returns the attachment and
// context to their pools. The padded target after the return shows the
// assert in ServerOf.
ServerContext::~ServerContext() {
    if (unkFC) {
        unkFC->~ServerNodeListBase();
        func_0013DB18(ContextServerOf(this)->nodeLists, unkFC);
    }
    if (attached) {
        delete attached;
    }
}

// Initialise the items and attachment, then notify the context unless suppressed.
void ServerContext::func_001309C0(int flag) {
    ServerResult *buffer[SERVER_RESULT_CAPACITY];
    ServerHeader *h = static_cast<ServerHeader *>(header);
    unkF4 = 0;
    unk108 = 0;
    unk10C = 0;
    if (h->IsType(2)) {
        func_00130D28();
    }
    for (unsigned int i = 0; i < 1; i++) {
        unk100[i] = 0xFFFFFFFF;
    }

    ServerAttachment *attachment = attached;
    if (attachment && attachment->values) {
        int length = attachment->length;
        int *values = attachment->values;
        for (int i = 0; i < length; i++) {
            values[i] = 1;
        }
    }

    ServerItem3 *item = static_cast<ServerItem3 *>(First(3));
    if (item) {
        if (attachment) {
            func_00100B78(item, 0, 0);
            item->unk3C = 1.0f;
            attachment->func_001365A8(item);
        }
        unsigned int i = 0;
        ServerHead *head = lists;
        for (; i < SERVER_LIST_COUNT; i++, head++) {
            for (ServerIterator it(*head); !it.Done(); it.Advance()) {
                LinkedItem *entry = it.Get();
                switch (entry->type) {
                case CAMERA_SERVER_TYPE:
                    static_cast<Camera *>(entry)->Bind();
                    break;
                case 30:
                    static_cast<ServerItem30 *>(entry)->Slot4();
                    break;
                case EMITTER_SERVER_TYPE:
                    static_cast<SoundEmitter *>(entry)->Bind();
                    break;
                case 15:
                    func_00156BD0(entry);
                    break;
                }
            }
        }
    }

    if (attachment) {
        if (!(attachment->flags & 2)) {
            attachment->func_00136728();
        }
        if (item) {
            unsigned int index = h->params.index;
            if (index >= item->func_00239260()->count) {
                index = 0;
            }
            float time = h->params.time;
            if (time == 0) {
                func_001007C8(item, index, 0, 0, 1, 0);
            } else {
                unsigned int count = func_001007C8(item, index, buffer, SERVER_RESULT_CAPACITY, 1, 0);
                for (unsigned int i = 0; i < count; i++) {
                    if (buffer[i]) {
                        buffer[i]->unk3C = buffer[i]->unk38;
                    }
                }
                func_001005D0(item, time);
            }
        }
    }

    for (ServerIterator it(List(4)); !it.Done(); it.Advance()) {
        ServerItem4 *entry = static_cast<ServerItem4 *>(it.Get());
        if (entry->callback) {
            entry->callback(entry);
        }
    }
    if (!flag) {
        ServerEvent event(0x7C);
        func_0011F5A8(D_0032E848[21], this, &event);
    }
}

// Defining the inline getter after its caller leaves the original out-of-line call.
inline AttachmentHeader *HeaderItem::func_00239260() const {
    return static_cast<AttachmentHeader *>(header);
}

// Build the matrix from the header's position, angles and scale.
void ServerContext::func_00130D28() {
    ServerHeader *h = static_cast<ServerHeader *>(header);
    Vector position = FloatVector(h->params.position.x, h->params.position.y, h->params.position.z, h->params.position.w);
    Vector angles = FloatVector(h->params.angleX, h->params.angleY, h->params.angleZ, 0.0f);
    float scale = h->params.scale;
    Matrix m;
    SetRotation(m, angles);
    Scale(m, FloatVector(scale));
    m.w = position;
    matrix = m;
    UpdateSerial();
}

// Take every type 1 item out of the context. Items of other types with flag 4
// go to slot 8 of their server. The walk advances first, because the calls
// can unlink the item.
void ServerContext::func_00130E60() {
    unsigned int instances = ListIndex(1);
    for (unsigned int i = 0; i < SERVER_LIST_COUNT; i++) {
        ServerIterator it(lists[i]);
        while (!it.Done()) {
            LinkedItem *item = it.Get();
            it.Advance();
            if (i == instances) {
                func_00131570(static_cast<ServerInstance *>(item));
            } else if (item->flags & 4) {
                ServerOf(item->type)->Slot8(item);
            }
        }
    }
}

// Pass every item without flag 4 to slot 6 of its server. The type 3 items
// take part only if bit 0 of unkF8 is set.
void ServerContext::func_00130F48() {
    unsigned int optional = ListIndex(3);
    for (unsigned int i = 0; i < SERVER_LIST_COUNT; i++) {
        if (i == optional && !(unkF8 & 1)) {
            continue;
        }
        ServerIterator it(lists[i]);
        while (!it.Done()) {
            LinkedItem *item = it.Get();
            it.Advance();
            if (!(item->flags & 4)) {
                ServerOf(item->type)->Slot6(item);
            }
        }
    }
}

// The same for the type 3 items alone.
void ServerContext::func_00131038() {
    ServerIterator it(List(3));
    while (!it.Done()) {
        LinkedItem *item = it.Get();
        it.Advance();
        if (!(item->flags & 4)) {
            ServerOf(item->type)->Slot6(item);
        }
    }
}

// Pass the type 3 items with flag 4 to slot 8 of their server.
void ServerContext::func_001310D0() {
    ServerIterator it(List(3));
    while (!it.Done()) {
        LinkedItem *item = it.Get();
        it.Advance();
        if (item->flags & 4) {
            ServerOf(item->type)->Slot8(item);
        }
    }
}

// Pass every item of one list to slot 9 of its server.
void ServerContext::func_00131168(unsigned int list) {
    ServerIterator it(lists[list]);
    while (!it.Done()) {
        LinkedItem *item = it.Get();
        it.Advance();
        ServerOf(item->type)->Slot9(item);
    }
}

// Do that for all lists, starting with those of types 23 and 4.
void ServerContext::func_001311E0() {
    func_00131168(ListIndex(23));
    func_00131168(ListIndex(4));
    for (unsigned int i = 0; i < SERVER_LIST_COUNT; i++) {
        func_00131168(i);
    }
}

// Link the item at the front of its type list. Only the instruction order shows
// the assert.
void ServerContext::func_00131248(LinkedItem *item) {
    GAME_ASSERT();
    item->owner = this;
    ServerLinkBase *head = &List(item->type);
    ServerLink *link = item;
    link->next = head->next;
    head->next = link;
}

// Unlink the item from its type list.
extern "C" void func_00131288(ServerContext *context, LinkedItem *item) {
    ServerLinkBase *prev = &context->List(item->type);
    ServerLink *link = item;
    while (prev->next != link) {
        prev = prev->next;
    }
    item->owner = 0;
    prev->next = link->next;
}

// Pass the items of one type with flag 4 to slot 8 of their server. The
// original tests for an empty list twice.
void ServerContext::func_00131300(unsigned int type) {
    if (List(type).next) {
        ServerIterator it(List(type));
        while (!it.Done()) {
            LinkedItem *item = it.Get();
            it.Advance();
            if (item->flags & 4) {
                ServerOf(item->type)->Slot8(item);
            }
        }
    }
}

// Pass those without flag 4 to slot 6, with the same two tests.
void ServerContext::func_001313B0(unsigned int type) {
    if (List(type).next) {
        ServerIterator it(List(type));
        while (!it.Done()) {
            LinkedItem *item = it.Get();
            it.Advance();
            if (!(item->flags & 4)) {
                ServerOf(item->type)->Slot6(item);
            }
        }
    }
}

// Take the instance into the context under a number. The first one also creates
// the node list. Slots 16 and 17 of a server enclose the allocation and look
// like the push and pop of a current object.
void ServerContext::func_00131460(ServerInstance *instance, int n) {
    instance->number = n;
    instance->UpdateSerial();
    func_00131248(instance);
    if (!nodes) {
        wadContext *wad = ContextServerOf(this)->wad;
        ServerOf(wad->type)->Slot16(wad);
        nodes = new ServerNodeList;
        ServerOf(27)->Slot17();
    }
    func_002323F8(this, instance);
}

// Assign a fresh serial before taking the instance out of the context.
void ServerContext::func_00131570(ServerInstance *instance) {
    instance->number = -1;
    instance->UpdateSerial();
    func_002324D8(this, instance);
    func_00131288(this, instance);
}

// Set the function that receives this context's events, and its argument.
void ServerContext::func_001315C8(ServerEventCallback callback, void *data) {
    unk108 = callback;
    unk10C = data;
}

// Return that function, and its argument if the caller wants it.
ServerEventCallback ServerContext::func_001315D8(void **data) {
    if (data) {
        *data = unk10C;
    }
    return unk108;
}

// Hand an event to that function.
void ServerContext::func_001315F0(ServerEvent *event) {
    if (unk108) {
        unk108(this, event, unk10C);
    }
}

// Write the matrix a number selects: one of the attachment's, identity (-1),
// the attachment as a whole (-2) or the context's own world matrix (-3). Any
// other negative number writes nothing.
void ServerContext::func_00131618(int index, Matrix *out) {
    if (index >= 0) {
        *out = attached->World(index);
    } else {
        switch (index) {
        case -1:
            SetIdentity(*out);
            break;
        case -2: {
            const Matrix &own = attached->Own();
            *out = Multiply(World(), own);
            break;
        }
        case -3:
            *out = World();
            break;
        }
    }
}

// Return the world matrix of the attachment as a whole.
Matrix ServerContext::func_00131848() {
    const Matrix &own = attached->Own();
    return Multiply(World(), own);
}

// Set flags in the context and in every context below it.
void ServerContext::func_00131960(unsigned int flags) {
    unkF8 |= flags;
    ServerIterator it(List(1));
    while (!it.Done()) {
        ServerContext *context = static_cast<ServerContext *>(it.Get());
        it.Advance();
        context->func_00131960(flags);
    }
}

// Clear them the same way.
void ServerContext::func_001319D0(unsigned int flags) {
    unkF8 &= ~flags;
    ServerIterator it(List(1));
    while (!it.Done()) {
        ServerContext *context = static_cast<ServerContext *>(it.Get());
        it.Advance();
        context->func_001319D0(flags);
    }
}
