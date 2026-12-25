#include "game/contextServer.h"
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
    func_00289910(name, value);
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
        unsigned int size = elements.count * sizeof(unsigned int);
        hashes = static_cast<unsigned int *>(func_0013DC78(func_0013E090(), size, 8));
        const AttachmentName *names = file->Names();
        unsigned int count = elements.count;
        for (unsigned int i = 0; i < count; i++) {
            hashes[i] = func_00175780(names[i].name, 0);
        }
        const AttachmentSource *source = file->Pose();
        pose = new (source->Size()) AttachmentSource(source->count, source->count8, source->count10);
        func_00289294(pose, source, source->Size());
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
ItemHeader *Class_002C0620::Slot10(const WadEntry *entry, const ItemHeader *data) {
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
            ServerGroup *group = static_cast<ServerGroup *>(ServerOf(child->type));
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
                if (type != SCRIPT_SERVER_TYPE && type != 23) {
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
                if (type == SCRIPT_SERVER_TYPE || type == 23) {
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
