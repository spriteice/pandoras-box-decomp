#include "game/contextServer.h"
#include "game/primContext.h"
#include "game/stdDynaString.h"
#include "game/stdDynaStringDB.h"
#include "game/unknown.h"
#include "game/wadContext.h"

// The first context server sets up all three pools in the current wad.
// Later servers find them in the same order on its pool list. The original
// reads all three before it stores the first.
Class_002C0620::Class_002C0620(const ServerRecord *record) : Class_002C0700(record) {
    wadContext *current = CurrentWad();
    ServerNodeHead *list = current->PoolList(1);
    if (!list) {
        contexts = func_00187868(current, 1, sizeof(ServerContext), 0, 32, sizeof(Vector));
        attachments = func_00187868(current, 1, sizeof(ServerAttachment), 0, 32, sizeof(Vector));
        nodeLists = func_00187868(current, 1, sizeof(ServerNodeList), 0, 32, sizeof(void *));
    } else {
        WadPoolNode *first = static_cast<WadPoolNode *>(list->next);
        WadPoolNode *second = static_cast<WadPoolNode *>(first->next);
        WadPoolNode *third = static_cast<WadPoolNode *>(second->next);
        Pool *contextPool = first->pool;
        Pool *attachmentPool = second->pool;
        Pool *nodeListPool = third->pool;
        contexts = contextPool;
        attachments = attachmentPool;
        nodeLists = nodeListPool;
    }
    unk98 = static_cast<const ContextServerRecord *>(record)->unk4C;
    unk9C = 0;
    unkA0 = 0;
}

// Construct a context in the server's pool.
LinkedItem *Class_002C0620::Slot19(ItemHeader *header) {
    return new (contexts) ServerContext(static_cast<ServerHeader *>(header), this);
}

// The context destroys its attachment but leaves both allocations to the server.
void Class_002C0620::Slot21(LinkedItem *item) {
    ServerContext *context = static_cast<ServerContext *>(item);
    context->~ServerContext();
    if (context->attached) {
        func_0013DB18(attachments, context->attached);
    }
    func_0013DB18(contexts, context);
}

// Find the attached header by name. The padded target after the lookup in
// Slot10's attachment path shows the assert.
inline ContextHeader::ContextHeader(unsigned int type, const char *subName) {
    tag = (type << 16) | 1;
    headers = 0;
    sub = 0;
    if (*subName) {
        sub = static_cast<ContextHeader *>(func_0017A658(subName));
        GAME_ASSERT();
    }
}

// The padded target before the name is copied, on both paths of Slot10, shows
// the assert.
inline void ContextHeader::SetName(const char *value) {
    GAME_ASSERT();
    strcpy(name, value);
}

// Copy the placement parameters as one block.
inline ServerHeader::ServerHeader(const ServerFile *file)
    : ContextHeader(file->Type(), file->subName) {
    params = file->params;
}

// Hash the names that follow the elements in the file and copy the pose. An
// empty record clears unk40 before the file supplies it.
inline AttachmentRecord::AttachmentRecord(const AttachmentFile *file)
    : ContextHeader(file->Type(), file->subName), elements(file->count, file->elements) {
    if (elements.count) {
        hashes = static_cast<unsigned int *>(
            AllocateAligned(elements.count * sizeof(unsigned int), 8));
        const AttachmentName *names = file->Names();
        unsigned int count = elements.count;
        for (unsigned int i = 0; i < count; i++) {
            hashes[i] = func_00175780(names[i].name, 0);
        }
        const AttachmentSource *source = file->Pose();
        pose = new (source->Size()) AttachmentSource(source->count, source->count8, source->count10);
        memcpy(pose, source, source->Size());
        unk3C = file->unk20;
    } else {
        hashes = 0;
        pose = 0;
        unk40 = 0;
        unk3C = 0;
    }
    unk40 = file->unk24;
}

// Make the record of a file in a wad. Type 2 has placement parameters. The
// original treats every other type as an attachment.
ItemHeader *Class_002C0620::Slot10(WadEntry *entry, const ItemHeader *data) {
    if (data->IsType(2)) {
        ServerHeader *header = new ServerHeader(static_cast<const ServerFile *>(data));
        header->SetName(entry->name);
        return header;
    }
    AttachmentRecord *record = new AttachmentRecord(static_cast<const AttachmentFile *>(data));
    record->SetName(entry->name);
    return record;
}

// The root's record has only the common header and an empty array.
ItemHeader *Class_002C0620::Slot14(int) {
    return new AttachmentRecord;
}

// Start the context and its immediate children. Notify the parent last.
int Class_002C0620::Slot25(LinkedItem *item) {
    ServerContext *context = static_cast<ServerContext *>(item);
    context->func_00130F48();
    if (context->nodes) {
        for (ServerNodeIterator it(&context->nodes->head); !it.Done(); it.Advance()) {
            it.Context()->func_00130F48();
            ServerEvent event(0x79);
            it.Context()->func_001315F0(&event);
        }
    }
    ServerEvent event(0x79);
    context->func_001315F0(&event);
    return 1;
}

// Slot 24 of the context server ends with this. Advance before Slot8 can
// unlink the child.
inline int InstanceServer::Slot24(LinkedItem *item) {
    ListInstance *instance = static_cast<ListInstance *>(item);
    if ((instance->flags & 2) && instance->nodes) {
        ServerItemListIterator it(instance->nodes);
        while (!it.Done()) {
            ListInstance *child = static_cast<ServerInstanceNode *>(it.current)->instance;
            it.Advance();
            Class_002C07E0 *group = static_cast<Class_002C07E0 *>(ServerOf(child->type));
            if (group->Lookup(child)) {
                child->flags |= 3;
                Slot8(child);
            }
        }
    }
    return 1;
}

// Notify the context and release its items before its children.
int Class_002C0620::Slot24(LinkedItem *item) {
    ServerContext *context = static_cast<ServerContext *>(item);
    ServerEvent event(0x7A);
    context->func_001315F0(&event);
    context->func_00130E60();
    return InstanceServer::Slot24(context);
}

// Create the items of the record and of those attached to it. Types 4 and 23
// wait until the context is initialised. Each of them needs the current context
// set again. The original reuses both cursors for the second pass.
int Class_002C0620::Slot22(LinkedItem *item, ItemHeader *header) {
    ServerContext *context = static_cast<ServerContext *>(item);
    InstanceServer::Slot22(context, header);
    ContextServer()->current = context;
    ContextHeader *record;
    RenderLink *link;
    for (record = static_cast<ContextHeader *>(header); record; record = record->sub) {
        RenderLink *headers = record->headers;
        if (headers) {
            for (link = headers->next; link != headers; link = link->next) {
                ItemHeader *child = static_cast<ItemHeaderNode *>(link)->header;
                unsigned int type = child->tag & 0xFFFF;
                if (type != SCRIPT_SERVER_TYPE && type != BEHAVIOR_SERVER_TYPE) {
                    ServerItem *created = ServerOf(type)->Slot5(child);
                    context->func_00131248(static_cast<LinkedItem *>(created));
                }
            }
        }
    }
    context->func_001309C0(1);
    for (record = static_cast<ContextHeader *>(header); record; record = record->sub) {
        RenderLink *headers = record->headers;
        if (headers) {
            for (link = headers->next; link != headers; link = link->next) {
                ItemHeader *child = static_cast<ItemHeaderNode *>(link)->header;
                unsigned int type = child->tag & 0xFFFF;
                if (type == SCRIPT_SERVER_TYPE || type == BEHAVIOR_SERVER_TYPE) {
                    ContextServer()->current = context;
                    ServerItem *created = ServerOf(type)->Slot5(child);
                    context->func_00131248(static_cast<LinkedItem *>(created));
                }
            }
        }
    }
    ContextServer()->current = 0;
    return 0;
}

// Notify the context and visit its lists before calling the type 21 server.
int Class_002C0620::Slot23(LinkedItem *item) {
    ServerContext *context = static_cast<ServerContext *>(item);
    ServerEvent event(0x7B);
    context->func_001315F0(&event);
    context->func_001311E0();
    func_0011F870(ServerOf(21), context);
    return 1;
}

// Finish walking the tree before removing flagged instances in visit order.
// The original appends without checking the array bound.
void Class_002C0620::Slot3() {
    LinkedItem *pending[CONTEXT_REMOVAL_CAPACITY];
    int count = 0;
    ServerTreeIterator it(tree);
    while (it.More()) {
        LinkedItem *item = it.Get();
        it.Advance();
        // The padded loop tail and the reset of skipChildren before
        // reading the flags show the assert.
        GAME_ASSERT();
        if (!(item->flags & SERVER_ITEM_SKIP_UPDATE) && (item->flags & 3)) {
            pending[count++] = item;
        }
    }
    for (int i = 0; i < count; i++) {
        Slot8(pending[i]);
    }
}

// Change the draw mask of the child servers of these four types.
void Class_002C0620::func_00134980(unsigned int bits, unsigned int mask) {
    for (RenderLink *link = list.head.next; link != &list.head; link = link->next) {
        ServerItem *item = static_cast<ServerItemNode *>(link)->item;
        if (item->type == 15 || item->type == 19 ||
            item->type == PRIM_SERVER_TYPE || item->type == SHADOW_SERVER_TYPE) {
            Class_002BF880 *server = static_cast<Class_002BF880 *>(item);
            server->drawMask = (server->drawMask & mask) | bits;
        }
    }
}

// Read the draw mask of the first such child.
unsigned int Class_002C0620::func_001349E8() {
    for (RenderLink *link = list.head.next; link != &list.head; link = link->next) {
        ServerItem *item = static_cast<ServerItemNode *>(link)->item;
        if (item->type == 15 || item->type == 19 ||
            item->type == PRIM_SERVER_TYPE || item->type == SHADOW_SERVER_TYPE) {
            return static_cast<Class_002BF880 *>(item)->drawMask;
        }
    }
    return 0;
}

// Set the function that receives this server's events, and its argument.
void Class_002C0620::func_00134A40(ContextServerCallback callback, void *data) {
    unk9C = callback;
    unkA0 = data;
}

// Hand an event to that function.
void Class_002C0620::func_00134A50(ServerEvent *event) {
    if (unk9C) {
        unk9C(this, event, unkA0);
    }
}

// Find the first context with this id if the server belongs to the wad.
ListInstance *Class_002C0620::func_00134A88(wadContext *source, unsigned short id) {
    if (source != wad) {
        return 0;
    }
    for (ServerTreeIterator it(tree); it.More(); it.Advance()) {
        ListInstance *instance = it.Get();
        if (static_cast<ServerHeader *>(instance->header)->params.unk0 == id) {
            return instance;
        }
    }
    return 0;
}

// Attach each context that names a parent to it, then notify all contexts.
// Those attached to a context of the default server have left this tree and
// are notified last. The original appends without checking the array bound.
void Class_002C0620::func_00134C20() {
    ServerContext *moved[CONTEXT_ATTACHMENT_CAPACITY];
    int count = 0;
    ServerTreeIterator it;
    it.Init(tree);
    while (it.More()) {
        ServerContext *context = static_cast<ServerContext *>(it.Get());
        it.Advance();
        if (context->owner) {
            continue;
        }
        int parentId = static_cast<ServerHeader *>(context->header)->params.unk3C;
        if (parentId < 0) {
            continue;
        }
        ServerContext *parent = 0;
        for (ServerTreeIterator search(tree); search.More(); search.Advance()) {
            ServerContext *candidate = static_cast<ServerContext *>(search.Get());
            if (candidate != context &&
                static_cast<ServerHeader *>(candidate->header)->params.unk0 == (unsigned short)parentId) {
                parent = candidate;
                break;
            }
        }
        if (!parent) {
            ItemServerRecord *record = static_cast<ItemServerRecord *>(
                func_00175958()->func_00175AB0("CXT_Default"));
            Class_002C0620 *server = record ? static_cast<Class_002C0620 *>(record->server) : 0;
            if (server) {
                parent = static_cast<ServerContext *>(server->func_00134A88(wad, parentId));
                // Only the order shows the assert. The lookup result is
                // saved before the array index is computed.
                GAME_ASSERT();
                moved[count++] = context;
            }
        }

        // The original assumes that the parent and its attachment exist.
        int number = static_cast<ServerHeader *>(context->header)->params.unk3E;
        // Only the order shows the assert. The matrix number is read
        // before the arguments of the call are set up.
        GAME_ASSERT();
        parent->func_00131460(context, number);
        ServerItem3 *item = static_cast<ServerItem3 *>(parent->First(3));
        if (item) {
            float time = item->unk3C * D_0029C658 / D_0029C658;
            item->unk3C = 0;
            func_00101888(item);
            item->unk3C = time;
        }

        // Make the placement relative to the matrix it hangs on.
        Matrix world = parent->attached->World(number);
        Matrix own = context->Local();
        context->matrix = Multiply(func_001853D8(world), own);
        context->UpdateSerial();
    }

    it.Init(tree);
    while (it.More()) {
        ServerContext *context = static_cast<ServerContext *>(it.Get());
        it.Advance();
        ServerEvent event(0x78);
        context->func_001315F0(&event);
    }
    for (int i = 0; i < count; i++) {
        ServerEvent event(0x78);
        moved[i]->func_001315F0(&event);
    }
}

// Collect the attached contexts before detaching them, then do the same for the
// child context servers. The original appends without checking the array bound.
void Class_002C0620::func_00135358() {
    ListInstance *pending[CONTEXT_ATTACHMENT_CAPACITY];
    int count = 0;
    ServerTreeIterator it;
    it.Init(tree);
    while (it.More()) {
        ListInstance *instance = it.Get();
        it.Advance();
        ServerHeader *header = static_cast<ServerHeader *>(instance->header);
        if (header->params.unk3C >= 0 && instance->owner) {
            pending[count++] = instance;
        }
    }
    for (int i = 0; i < count; i++) {
        ListInstance *instance = pending[i];
        instance->owner->func_00131570(instance);
    }
    ServerItemListIterator children(&list.head);
    while (!children.Done()) {
        ServerItem *item = static_cast<ServerItemNode *>(children.current)->item;
        children.Advance();
        if (item->type == 1) {
            static_cast<Class_002C0620 *>(item)->func_00135358();
        }
    }
}
