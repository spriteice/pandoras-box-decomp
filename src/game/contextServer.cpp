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
    unk4 = 0;
    sub = 0;
    if (*subName) {
        sub = static_cast<ItemHeader *>(func_0017A658(subName));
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
