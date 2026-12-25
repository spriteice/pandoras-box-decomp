#ifndef GAME_SERVERCONTEXT_H
#define GAME_SERVERCONTEXT_H

#include "game/assert.h"
#include "game/heap.h"
#include "game/instanceHeader.h"
#include "game/packet.h"

// These names are ours and describe only the structure of the objects.
const unsigned int SERVER_LIST_COUNT = 13;
const unsigned int SERVER_NODE_STACK_CAPACITY = 16;
const unsigned int SERVER_RESULT_CAPACITY = 128;
const unsigned int ATTACHMENT_FLAG_WORDS = 8;
const unsigned int FLAG_WORD_BITS = 32;
const unsigned int SERVER_TYPE_COUNT = 256;
const unsigned int SERVER_ITEM_MAGIC = 0xDEADBEEF;

struct ServerContext;
struct ServerEvent;
struct AttachmentNode;

extern unsigned int D_0032EC58[];
extern unsigned long D_0029BDF8;

struct ServerHeader : ItemHeader {
    char pad4[4];                   // 0x4
    ServerHeader *sub;              // 0x8
    char padC[8];                   // 0xC
    unsigned int count;             // 0x14
    char pad18[0xE];                // 0x18
    unsigned short unk26;           // 0x26
    FileRow position;               // 0x28
    float angleX;                   // 0x38
    float angleY;                   // 0x3C
    float angleZ;                   // 0x40
    float scale;                    // 0x44
    char pad48[0x10];               // 0x48
    float time;                     // 0x58
    unsigned short index;           // 0x5C
    char pad5E[6];                  // 0x5E
    ServerContext *context;         // 0x64

    bool IsType(unsigned int type) const {
        return ((tag & 0x0FFFFFFF) >> 16) == type;
    }
};

struct ServerMagic {
    unsigned int value;             // 0x0

    ~ServerMagic() {}
};

// The magic member gives ServerItem a nontrivial implicit destructor.
struct ServerItem {
    unsigned short type;            // 0x0
    unsigned short id;              // 0x2
    unsigned short flags;           // 0x4
    unsigned short unk6;            // 0x6
    void *unk8;                     // 0x8
    int unkC;                       // 0xC
    ServerMagic magic;              // 0x10

    // The original stores the magic last.
    ServerItem(unsigned int tag) : flags(0x20), unk8(0), unkC(0) {
        id = (tag >> 16) & 0xFFF;
        type = tag;
        magic.value = SERVER_ITEM_MAGIC;
    }
};

struct ServerLink;

// The written constructor makes the compiler emit ServerLink's implicit one.
struct ServerLinkBase {
    ServerLink *next;               // 0x0

    ServerLinkBase() {}
};

struct ServerLink : ServerLinkBase {};

struct ServerHeadBase : ServerLinkBase {
    ServerHeadBase() {
        next = 0;
    }
};

struct ServerHead : ServerHeadBase {};

struct LinkedItem : ServerItem, ServerLink {
    ServerContext *owner;           // 0x18

    LinkedItem(ItemHeader *h) : ServerItem(h->tag), owner(0) {}
    ~LinkedItem();
};

struct ServerIterator {
    ServerLink *current;            // 0x0

    ServerIterator(ServerHead &head) {
        current = head.next;
    }

    bool Done() const {
        return !current;
    }

    void Advance() {
        current = current->next;
    }

    LinkedItem *Get() const {
        return static_cast<LinkedItem *>(current);
    }
};

struct HeaderItem : LinkedItem {
    ItemHeader *header;             // 0x1C

    HeaderItem(ItemHeader *h) : LinkedItem(h), header(h) {}

    ServerHeader *func_00239260() const;
};

struct ServerInstance : HeaderItem {
    Matrix matrix;                  // 0x20
    short number;                   // 0x60
    short unk62;                    // 0x62
    unsigned long serial;           // 0x68

    ServerInstance(ServerHeader *header);
    ServerInstance(InstanceHeader *header);
    void func_001300C8(const InstanceHeader *header);
    void func_00130140(Matrix *out);
    AttachmentNode *func_00130240();
    int func_001302B8();

    void UpdateSerial() {
        unsigned long next = ++D_0029BDF8;
        serial = number == -1 ? next : 0;
    }

    void operator delete(void *p) {
        func_0013DB98(p);
    }
};

struct PlacedInstance : ServerInstance {
    Matrix matrix70;                // 0x70

    PlacedInstance(ServerHeader *header);
    PlacedInstance(InstanceHeader *header);
    bool func_001303D0(unsigned long next);

    // Bring the world matrix up to date before handing it out. Without a
    // number the instance's own matrix serves.
    const Matrix &World() {
        if (number == -1) {
            return matrix;
        }
        if (serial != D_0029BDF8) {
            func_001303D0(D_0029BDF8);
        }
        return matrix70;
    }

    void SetWorld(const Matrix &m) {
        matrix70 = m;
    }
};

struct ServerNodeIterator {
    RenderLink *head;               // 0x0
    RenderLink *current;            // 0x4

    void Init(RenderLink *list) {
        head = list;
        current = list->next;
    }

    ServerNodeIterator() {}

    ServerNodeIterator(RenderLink *list) {
        Init(list);
    }

    bool Done() const {
        return current == head;
    }

    void Advance() {
        current = current->next;
    }
};

struct ServerNodeHead : RenderLink {
    ServerNodeHead() {
        next = this;
        prev = this;
    }

    // Advance before the pool overwrites the link.
    void Clear() {
        ServerNodeIterator it(this);
        while (!it.Done()) {
            RenderLink *node = it.current;
            it.Advance();
            func_0013DB18(D_002C7910, node);
        }
        next = this;
        prev = this;
    }
};

// func_00131460 calls this struct's implicit constructor and ignores the
// result, so a written constructor must sit between the two.
struct ServerNodeListBase {
    ServerNodeHead head;            // 0x0

    ~ServerNodeListBase() {
        head.Clear();
    }
};

struct ServerNodeList : ServerNodeListBase {
    ServerNodeList() {}
};

struct ListInstance : PlacedInstance {
    unsigned int unkB0;             // 0xB0
    ServerNodeList *nodes;          // 0xB4

    ListInstance(ServerHeader *header);
    ~ListInstance();
};

// Each level walks one circular list of instances.
struct ServerInstanceNode : RenderLink {
    ListInstance *instance;         // 0x8
};

struct ServerNodeStack {
    ServerNodeIterator entries[SERVER_NODE_STACK_CAPACITY]; // 0x0
    int top;                        // 0x80

    ServerNodeStack() : top(-1) {}

    // func_00132088 matches only if the result is an int, not a bool.
    int Empty() const {
        return top < 0;
    }

    ServerNodeIterator &Top() {
        return entries[top];
    }

    // The padded target after the initial push shows the assert.
    void Push(const ServerNodeIterator &it) {
        GAME_ASSERT();
        entries[++top] = it;
    }

    // The padded target after the loop over exhausted lists shows the assert.
    void Pop() {
        GAME_ASSERT();
        top--;
    }
};

// Walks the tree of instances below a context, parents before children. About
// 26 functions have a copy.
struct ServerTreeIterator {
    ServerNodeStack stack;          // 0x0
    int skipChildren;               // 0x84

    // Both pushes copy an empty iterator before filling in its two links.
    void PushList(ServerNodeList *list) {
        stack.Push(ServerNodeIterator());
        stack.Top().Init(&list->head);
    }

    ServerTreeIterator(ListInstance *root) : skipChildren(0) {
        ServerNodeList *list = root->nodes;
        if (list && list->head.next != &list->head) {
            PushList(list);
        }
    }

    bool More() const {
        return !stack.Empty();
    }

    ListInstance *Get() {
        return static_cast<ServerInstanceNode *>(stack.Top().current)->instance;
    }

    // Only the order shows the assert. The instance load precedes the flag.
    void SkipChildren() {
        GAME_ASSERT();
        skipChildren = 1;
    }

    // Only the order shows this assert too. The flag store precedes the
    // copies of the stack and iterator pointers.
    void Advance() {
        GAME_ASSERT();
        ServerNodeIterator *it = &stack.Top();
        ServerNodeList *list = Get()->nodes;
        if (!skipChildren && list && list->head.next != &list->head) {
            PushList(list);
        } else {
            it->Advance();
            while (it->Done()) {
                stack.Pop();
                if (!More()) {
                    break;
                }
                it = &stack.Top();
                it->Advance();
            }
        }
        skipChildren = 0;
    }
};

// A node of the list that func_00130240 searches by id.
struct AttachmentNode : RenderLink {
    char pad8[0x14];                // 0x8
    int id;                         // 0x1C
    char pad20[0x40];               // 0x20
    void **unk60;                   // 0x60
    int *unk64;                     // 0x64
};

struct AttachmentNodes {
    char pad0[0x20];                // 0x0
    RenderLink head;                // 0x20
};

// A negative value selects a matrix of the array over the attachment's own.
struct AttachmentSource {
    char pad0[0x18];                // 0x0
    int unk18;                      // 0x18
};

struct ServerAttachment {
    Matrix matrix;                  // 0x0
    unsigned long serial;           // 0x40
    ServerContext *context;         // 0x48
    char pad4C[4];                  // 0x4C
    Matrix *unk50;                  // 0x50
    int *values;                    // 0x54
    char pad58[4];                  // 0x58
    unsigned short length;          // 0x5C
    unsigned short flags;           // 0x5E
    AttachmentSource *unk60;        // 0x60
    unsigned int numberFlags[ATTACHMENT_FLAG_WORDS]; // 0x64
    unsigned short unk84;           // 0x84
    unsigned short index;           // 0x86
    AttachmentNodes *nodes;         // 0x88
    Matrix *worlds;                 // 0x8C

    ServerAttachment(ServerContext *context, ServerHeader *header);
    ~ServerAttachment();

    void Update();

    const Matrix &World(int number);

    const Matrix &Own() const {
        if (unk60->unk18 >= 0) {
            return matrix;
        }
        return unk50[index];
    }

    Matrix Apply(const Matrix &m) const {
        return Multiply(Own(), m);
    }

    int NumberFlag(unsigned int number) const {
        return numberFlags[number / FLAG_WORD_BITS] & (1 << (number % FLAG_WORD_BITS));
    }

    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    void operator delete(void *) {}
};

struct Server;
struct wadContext;

// The root class of all servers, Class_002C0978. A wadContext is one too. Slots
// 14 to 18 have default bodies. Where a class overrides the last three, they
// push, pop and return its current object.
struct ServerRecord;

struct ServerBase : ServerItem {
    unsigned int unk14;             // 0x14
    unsigned int unk18;             // 0x18
    unsigned int unk1C;             // 0x1C

    ServerBase(const ServerRecord *record);
    virtual ~ServerBase();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerContext *Slot5(ServerHeader *header);
    virtual void Slot6(LinkedItem *item);
    virtual void Slot7();
    virtual void Slot8(LinkedItem *item);
    virtual void Slot9(LinkedItem *item);
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();
    virtual void Slot13();
    virtual void Slot14();
    virtual void Slot15();
    virtual void Slot16(ServerBase *object);
    virtual void Slot17();
    virtual ServerBase *Slot18();
};

// Class_002C07E0, a base of the type 1 server. Other classes give the slots
// after 18 other meanings. Its fields are not described yet.
struct ServerGroup : ServerBase {
    ServerGroup(const ServerRecord *record);
    virtual void Slot19();
    virtual Server *Slot20(ServerContext *context);
};

// The server of one wad, Class_002C0620.
struct Server : ServerBase {
    char pad24[0x64];               // 0x24
    wadContext *unk88;              // 0x88
    Pool *contexts;                 // 0x8C
    Pool *attachments;              // 0x90
    Pool *nodeLists;                // 0x94

    Server(const ServerRecord *record);
};

// The server of each item type. The callers match only with the assert, and it
// aligns the target after the call in func_00130E60.
extern ServerBase *D_0032E848[SERVER_TYPE_COUNT];

inline ServerBase *ServerOf(unsigned int type) {
    GAME_ASSERT();
    return D_0032E848[type];
}

// The type 1 server finds the server of the wad a context comes from.
inline ServerGroup *ContextServer() {
    return static_cast<ServerGroup *>(ServerOf(1));
}

// The number of the context list that holds a type. Only the instruction order
// in its callers shows the assert.
inline unsigned int ListIndex(unsigned int type) {
    GAME_ASSERT();
    return D_0032EC58[type];
}

typedef void (*ServerEventCallback)(ServerContext *, ServerEvent *, void *);

struct ServerContext : ListInstance {
    ServerHead lists[SERVER_LIST_COUNT]; // 0xC0
    unsigned int unkF4;             // 0xF4
    unsigned int unkF8;             // 0xF8
    ServerNodeListBase *unkFC;      // 0xFC
    unsigned int unk100[1];         // 0x100
    ServerAttachment *attached;     // 0x104
    ServerEventCallback unk108;     // 0x108
    void *unk10C;                   // 0x10C

    ServerContext(ServerHeader *header, Server *server);
    ~ServerContext();

    ServerHead &List(unsigned int type) {
        return lists[ListIndex(type)];
    }

    LinkedItem *First(unsigned int type) {
        ServerIterator it(List(type));
        if (!it.Done()) {
            return it.Get();
        }
        return 0;
    }

    void func_001309C0(int flag);
    void func_00130D28();
    void func_00130E60();
    void func_00130F48();
    void func_00131038();
    void func_001310D0();
    void func_00131168(unsigned int list);
    void func_001311E0();
    void func_00131248(LinkedItem *item);
    void func_00131300(unsigned int type);
    void func_001313B0(unsigned int type);
    void func_00131460(ServerInstance *instance, int number);
    void func_00131570(ServerInstance *instance);
    void func_001315C8(ServerEventCallback callback, void *data);
    ServerEventCallback func_001315D8(void **data);
    void func_001315F0(ServerEvent *event);
    void func_00131618(int index, Matrix *out);
    Matrix func_00131848();
    void func_00131960(unsigned int flags);
    void func_001319D0(unsigned int flags);

    void operator delete(void *) {}
};

extern "C" void func_00131288(ServerContext *context, LinkedItem *item);

// Items can also be destroyed after their owner has removed them.
inline LinkedItem::~LinkedItem() {
    if (owner) {
        func_00131288(owner, this);
    }
}

inline ListInstance::ListInstance(ServerHeader *header)
    : PlacedInstance(header), unkB0(0), nodes(0) {
}

// Define this after LinkedItem so its destructor inlines into HeaderItem.
inline ListInstance::~ListInstance() {
    if (nodes) {
        delete nodes;
    }
}

struct ServerEvent {
    short type;                     // 0x0
    unsigned int unk4;              // 0x4
    unsigned int unk8;              // 0x8
    unsigned int unkC;              // 0xC
    unsigned int unk10;             // 0x10
};

// func_001007C8 collects the results of virtual calls on the item's nodes.
struct ServerResult {
    char pad0[0x38];                // 0x0
    unsigned int unk38;             // 0x38
    unsigned int unk3C;             // 0x3C
};

// ee-gcc needs a constructor declared in each class derived from HeaderItem.
// The signatures of the four below are unknown. Theirs are copied from the base.
struct ServerItem3 : HeaderItem {
    RenderLink head;                // 0x20
    char pad28[0x14];               // 0x28
    float unk3C;                    // 0x3C

    ServerItem3(ItemHeader *header);
};

struct ServerItem4;
typedef void (*ServerItemCallback)(ServerItem4 *);

struct ScriptMirror;

// The script's data begins at an offset from the base.
struct ServerItem4 : HeaderItem {
    char pad20[0xA];                // 0x20
    short unk2A;                    // 0x2A
    ServerItemCallback unk2C;       // 0x2C
    ServerItemCallback unk30;       // 0x30
    char pad34[8];                  // 0x34
    ServerItemCallback callback;    // 0x3C
    char pad40[0xC];                // 0x40
    ScriptMirror *unk4C;            // 0x4C
    char *unk50;                    // 0x50
    char pad54[4];                  // 0x54
    unsigned int unk58;             // 0x58

    ServerItem4(ItemHeader *header);
};

// func_00131C18 sets the first value back to the second if the item allows it.
struct ItemEntry {
    char pad0[0x30];                // 0x0
    float unk30;                    // 0x30
    float unk34;                    // 0x34
    char pad38[0xC];                // 0x38
    ServerItem3 *item;              // 0x44
};

struct ItemEntries {
    int count;                      // 0x0
    ItemEntry **entries;            // 0x4
};

struct ServerItem15 : PlacedInstance {
    char padB0[0x20];               // 0xB0
    ItemEntries *entries;           // 0xD0

    ServerItem15(ServerHeader *header);
};

struct ServerItem30 : HeaderItem {
    char pad20[0x58];               // 0x20

    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();

    ServerItem30(ItemHeader *header);
};

extern "C" void func_001005D0(ServerItem3 *item, float time);
extern "C" unsigned int func_001007C8(ServerItem3 *item, unsigned int index, ServerResult **buffer,
                                      unsigned int capacity, int arg4, int arg5);
extern "C" void func_001004B8(ServerItem3 *item);
extern "C" unsigned int func_00100AB8(ServerItem3 *item);
extern "C" void func_00100B78(ServerItem3 *item, int arg1, int arg2);
extern "C" void func_0011F5A8(ServerBase *server, ServerContext *context, ServerEvent *event);
extern "C" void func_0011F870(ServerBase *server, ServerContext *context);
extern "C" void func_001365A8(ServerAttachment *attached, ServerItem3 *item);
extern "C" void func_00136728(ServerAttachment *attached);
extern "C" void func_00136990(ServerAttachment *attached, unsigned long serial);
extern "C" void func_0013EBD0(LinkedItem *item);
extern "C" void func_00156B00(LinkedItem *item);
extern "C" void func_00156BD0(LinkedItem *item);
extern "C" void func_0015BAB8(LinkedItem *item);
extern "C" void func_001707B8(LinkedItem *item);
extern "C" void func_00170938(LinkedItem *item);
extern "C" void func_002323F8(ServerContext *context, ServerInstance *instance);
extern "C" void func_002324D8(ServerContext *context, ServerInstance *instance);

// Only the instruction order shows the assert.
inline void ServerAttachment::Update() {
    GAME_ASSERT();
    if (serial != D_0029BDF8) {
        func_00136990(this, D_0029BDF8);
    }
}

// The matrix of one number, brought up to date.
inline const Matrix &ServerAttachment::World(int number) {
    Update();
    return worlds[number];
}

#endif
