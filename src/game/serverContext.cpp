#include "game/serverContext.h"

// A type 2 header points back to its context and may carry a type 4 header for
// the attachment. A type 4 header describes the attachment itself.
ServerContext::ServerContext(ServerHeader *h, Server *server)
    : ListInstance(h), unkF8(0), attached(0) {
    if (h->IsType(2)) {
        ServerHeader *sub = h->sub;
        unkF8 = h->unk26;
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
// context to their pools. The padded target after the return shows the assert.
ServerContext::~ServerContext() {
    if (unkFC) {
        unkFC->~ServerNodeListBase();
        GAME_ASSERT();
        func_0013DB18(D_0032E848[1]->Slot20(this)->nodeLists, unkFC);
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
            func_001365A8(attachment, item);
        }
        unsigned int i = 0;
        ServerHead *head = lists;
        for (; i < SERVER_LIST_COUNT; i++, head++) {
            for (ServerIterator it(*head); !it.Done(); it.Advance()) {
                LinkedItem *entry = it.Get();
                switch (entry->type) {
                case 9:
                    func_0013EBD0(entry);
                    break;
                case 30:
                    static_cast<ServerItem30 *>(entry)->Slot4();
                    break;
                case 26:
                    func_001707B8(entry);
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
            func_00136728(attachment);
        }
        if (item) {
            unsigned int index = h->index;
            if (index >= item->func_00239260()->count) {
                index = 0;
            }
            float time = h->time;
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
        ServerEvent event;
        event.type = 0x7C;
        event.unk4 = 0;
        event.unk8 = 0;
        event.unkC = 0;
        event.unk10 = 0;
        func_0011F5A8(D_0032E848[21], this, &event);
    }
}

// Defining the inline getter after its caller leaves the original out-of-line call.
inline ServerHeader *HeaderItem::func_00239260() const {
    return static_cast<ServerHeader *>(header);
}

// Build the matrix from the header's position, angles and scale.
void ServerContext::func_00130D28() {
    ServerHeader *h = static_cast<ServerHeader *>(header);
    Vector position = FloatVector(h->position.x, h->position.y, h->position.z, h->position.w);
    Vector angles = FloatVector(h->angleX, h->angleY, h->angleZ);
    float scale = h->scale;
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

// Assign a fresh serial before taking the instance out of the context.
void ServerContext::func_00131570(ServerInstance *instance) {
    instance->number = -1;
    instance->UpdateSerial();
    func_002324D8(this, instance);
    func_00131288(this, instance);
}
