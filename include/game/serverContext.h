#ifndef GAME_SERVERCONTEXT_H
#define GAME_SERVERCONTEXT_H

#include "game/assert.h"
#include "game/bits.h"
#include "game/heap.h"
#include "game/instanceHeader.h"
#include "game/libc.h"
#include "game/packet.h"

// These names are ours and describe only the structure of the objects.
const unsigned int SERVER_RECORD_FLAG = 0x8000;
const unsigned int SERVER_INDEX_STACK_CAPACITY = 16;
const unsigned int CONTEXT_SERVER_TYPE = 1;
const unsigned int CONTEXT_LIST_INDEX_COUNT = 64;
const unsigned int SERVER_LIST_COUNT = 13;
const unsigned int SERVER_NODE_STACK_CAPACITY = 16;
const unsigned int SERVER_RESULT_CAPACITY = 128;
const unsigned int CONTEXT_REMOVAL_CAPACITY = 64;
const unsigned int CONTEXT_ATTACHMENT_CAPACITY = 32;
const unsigned int ATTACHMENT_FLAG_WORDS = 8;
const unsigned int FLAG_WORD_BITS = 32;
const unsigned int SERVER_TYPE_COUNT = 256;
const unsigned int SERVER_ITEM_ACTIVE = 4;
const unsigned int SERVER_ITEM_SKIP_UPDATE = 0x10;
const unsigned int SERVER_ITEM_MAGIC = 0xDEADBEEF;

struct ServerContext;
struct ListInstance;
struct ServerEvent;
struct AttachmentNode;
struct AttachmentRecord;
struct AttachmentElement;
struct ServerItem3;

extern unsigned int D_0029BE08;
extern unsigned int D_0032EC58[CONTEXT_LIST_INDEX_COUNT];
extern "C" void func_00135FC0(unsigned int type);
extern "C" ServerContext *func_00135FE8(const char *name);
extern unsigned long D_0029BDF8;
extern float D_0029C658; // Seconds per frame

struct ServerFile;

// An entry in the circular list of headers that a record can own.
struct ItemHeaderNode : RenderLink {
    ItemHeader *header;             // 0x8

    void Init(ItemHeader *value) {
        next = 0;
        prev = 0;
        header = value;
    }
};

// Context, script and server records all start with that list.
struct ItemRecord : ItemHeader {
    RenderLink *headers;            // 0x4
};

// The start of both records a context can be made from.
struct ContextHeader : ItemRecord {
    ContextHeader *sub;             // 0x8
    char name[24];                  // 0xC

    ContextHeader(unsigned int type, const char *subName);
    void SetName(const char *value);

    ContextHeader() {
        tag = 1;
        headers = 0;
        sub = 0;
    }
};

// The file and the type 2 record hold the same block of placement parameters.
struct ContextParams {
    unsigned short unk0;            // 0x0 Context id
    unsigned short unk2;            // 0x2
    FileRow position;               // 0x4
    float angleX;                   // 0x14
    float angleY;                   // 0x18
    float angleZ;                   // 0x1C
    float scale;                    // 0x20
    char pad24[0x10];               // 0x24
    float time;                     // 0x34
    unsigned short index;           // 0x38
    char pad3A[2];                  // 0x3A
    short unk3C;                    // 0x3C Parent context id, negative for none
    unsigned short unk3E;           // 0x3E Matrix number on the parent

    ContextParams() {}
};

// The type 2 record places a context and can name its attachment's record.
struct ServerHeader : ContextHeader {
    ContextParams params;           // 0x24
    ServerContext *context;         // 0x64

    ServerHeader(const ServerFile *file);
};

struct AttachmentPart;

struct AttachmentEntry {
    unsigned short type;            // 0x0
    unsigned char unk2;             // 0x2
    unsigned char unk3;             // 0x3
};

struct AttachmentHeader : ItemHeader {
    char pad4[0xC];                 // 0x4
    unsigned short entryCount;      // 0x10
    unsigned short partCount;       // 0x12
    unsigned int count;             // 0x14
    unsigned int offsets[1];        // 0x18

    AttachmentEntry *func_00239228(unsigned int index);
    AttachmentPart *Part(unsigned int index);
};

struct ServerMagic {
    unsigned int value;             // 0x0

    ~ServerMagic() {}
};

struct ServerItemTag {
    unsigned short type;            // 0x0
    unsigned short id;              // 0x2
    unsigned short flags;           // 0x4
    unsigned short unk6;            // 0x6

    ServerItemTag() : flags(0x20) {}
};

// The circular list in Slot24 links items through this second base at 0x8.
struct ServerItemLink : RenderLink {
    ServerItemLink() {
        next = 0;
        prev = 0;
    }
};

// What a server keeps in its list. A playing sound has no magic after it.
struct ServerItemBase : ServerItemTag, ServerItemLink {
    ServerItemBase(unsigned int tag) {
        id = (tag >> 16) & 0xFFF;
        type = tag;
    }
};

// The magic member gives ServerItem a nontrivial implicit destructor.
struct ServerItem : ServerItemBase {
    ServerMagic magic;              // 0x10

    // The original stores the magic last.
    ServerItem(unsigned int tag) : ServerItemBase(tag) {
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
    ~HeaderItem();

    AttachmentHeader *func_00239260() const;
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

    // The copy in func_00134C20 reads the rows through a reference.
    const Matrix &Local() const {
        return matrix;
    }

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

    ListInstance *Instance() const;
    ServerContext *Context() const;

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
    void Reset() {
        next = this;
        prev = this;
    }

    ServerNodeHead() {
        Reset();
    }

    bool Empty() {
        return next == this;
    }

    // Only the order in func_00172D60 shows the assert. Unlink reads the next link
    // again before the previous one.
    void PushBack(RenderLink *link) {
        GAME_ASSERT();
        link->InsertBefore(this);
    }

    // Advance before the pool overwrites the link.
    void Clear() {
        ServerNodeIterator it(this);
        while (!it.Done()) {
            RenderLink *node = it.current;
            it.Advance();
            func_0013DB18(D_002C7910.pool, node);
        }
        Reset();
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

    // Defined here so that InstanceTree::Init inlines it.
    ListInstance(ServerHeader *header) : PlacedInstance(header), unkB0(0), nodes(0) {}
    ~ListInstance();

    // Align the root's matrices on the current heap.
    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
};

// Each level walks one circular list of instances.
struct ServerInstanceNode : RenderLink {
    ListInstance *instance;         // 0x8
};

// Each entry links an instance through a separate node.
inline ListInstance *ServerNodeIterator::Instance() const {
    return static_cast<ServerInstanceNode *>(current)->instance;
}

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

// Both trees walk circular lists, parents before children. Only the way
// a link leads to an object and its child list differs.
struct TreeIteratorBase {
    ServerNodeStack stack;          // 0x0
    bool skipChildren;              // 0x84

    // Both pushes copy an empty iterator before filling in its two links.
    void PushList(RenderLink *list) {
        stack.Push(ServerNodeIterator());
        stack.Top().Init(list);
    }

    TreeIteratorBase() : skipChildren(false) {}

    void Start(RenderLink *list) {
        if (list && list->next != list) {
            PushList(list);
        }
    }

    bool More() const {
        return !stack.Empty();
    }

    // Only the order shows the assert. The instance load precedes the flag.
    void SkipChildren() {
        GAME_ASSERT();
        skipChildren = true;
    }
};

struct InstanceTree;

// Walks the tree of instances below a context. About 26 functions have a copy.
struct ServerTreeIterator : TreeIteratorBase {
    ServerTreeIterator() {}
    ServerTreeIterator(InstanceTree &tree);

    ServerTreeIterator(ListInstance *root) {
        ServerNodeList *list = root->nodes;
        Start(list ? &list->head : 0);
    }

    void Init(InstanceTree &tree);

    // Only the order shows the assert. Slot3 reads the top index at
    // the loop head and fetches the instance before advancing.
    ListInstance *Get() {
        GAME_ASSERT();
        return stack.Top().Instance();
    }

    // Only the order shows this assert. The flag store precedes the
    // copies of the stack and iterator pointers.
    void Advance() {
        GAME_ASSERT();
        ServerNodeIterator *it = &stack.Top();
        ServerNodeList *nodes = it->Instance()->nodes;
        RenderLink *list = nodes ? &nodes->head : 0;
        if (!skipChildren && list && list->next != list) {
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
        skipChildren = false;
    }
};

// Each group in a node has its own circular list of objects.
struct AttachmentGroup : RenderLink {
    RenderLink head;                // 0x8
};

// Class_002BF990. The nodes created in func_00100EA8 have this base,
// with the vtable pointer at 0x5C and the value pointers following it.
struct AttachmentNodeBase : RenderLink {
    AttachmentHeader *header;       // 0x8
    unsigned int groupCount;        // 0xC
    ServerItem3 *item;              // 0x10
    RenderLink groups;              // 0x14
    int id;                         // 0x1C
    char pad20[4];                  // 0x20
    unsigned int unk24;             // 0x24
    unsigned int kind;              // 0x28
    char pad2C[0x30];               // 0x2C

    virtual ~AttachmentNodeBase();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4() = 0;
    virtual void Slot5();
    virtual void Slot6();
    virtual void Slot7() = 0;
    virtual void Slot8();
    virtual void Slot9();
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();

    void *PartData(unsigned int index);
};

// A node of the list that func_00130240 searches by id.
struct AttachmentNode : AttachmentNodeBase {
    void **unk60;                   // 0x60
    int *unk64;                     // 0x64

    void Bind(void *value, int count = 1);
};

// The pose of an attachment, a block of variable length. A negative unk18
// selects a matrix of the array over the attachment's own.
struct AttachmentSource {
    unsigned int count;             // 0x0
    unsigned int offset4;           // 0x4
    unsigned int count8;            // 0x8
    unsigned int offsetC;           // 0xC
    unsigned int count10;           // 0x10
    char pad14[4];                  // 0x14
    int unk18;                      // 0x18
    char pad1C[4];                  // 0x1C
    unsigned int offset20;          // 0x20
    unsigned int offset24;          // 0x24
    unsigned int offset28;          // 0x28
    unsigned int offset2C;          // 0x2C
    Matrix matrices[1];             // 0x30

    // All four offsets are relative to the start of the pose.
    Vector *Positions() {
        return (Vector *)((char *)this + offset20);
    }

    // One rotation vector per element.
    Vector *Angles() {
        return (Vector *)((char *)this + offset24);
    }

    // The three scale factors share one vector per element.
    Vector *Scales() {
        return (Vector *)((char *)this + offset28);
    }

    // The attachment also keeps a pointer to this fourth vector array.
    Vector *Array2C() {
        return (Vector *)((char *)this + offset2C);
    }

    // The count10 matrices that some elements have beside their own.
    Matrix *MatricesC() {
        return (Matrix *)((char *)this + offsetC);
    }

    // One bit for each element, just before those matrices. The bits that are
    // set number the elements they belong to, in order.
    const unsigned int *ElementBitsC() const {
        return (const unsigned int *)((const char *)this + offsetC
                                      - ATTACHMENT_FLAG_WORDS * sizeof(unsigned int));
    }

    // Clear the whole variable-length block before laying out its arrays.
    AttachmentSource(unsigned int a, unsigned int b, unsigned int c) {
        func_0028943C(this, 0, Size(a, b, c));
        count = a;
        count8 = b;
        count10 = c;
        offset4 = sizeof(AttachmentSource) + (a - 1) * sizeof(Matrix);
        // The original adds the size of the second array in one step.
        unsigned int secondSize = b * sizeof(Matrix) + 2 * sizeof(Vector);
        offsetC = offset4 + secondSize;
        offset20 = offsetC + c * sizeof(Matrix);
        offset24 = offset20 + a * sizeof(Vector);
        offset28 = offset24 + a * sizeof(Vector);
        offset2C = offset28 + a * sizeof(Vector);
    }

    // The first matrix is part of the header. Defined after the constructor,
    // this stays out of line for the clear and inlines for allocation and copying.
    static unsigned int Size(unsigned int a, unsigned int b, unsigned int c) {
        return sizeof(AttachmentSource) + (a - 1) * sizeof(Matrix) + b * sizeof(Matrix)
            + c * sizeof(Matrix) + (a * sizeof(Vector) + sizeof(Vector)) * 4;
    }

    unsigned int Size() const {
        return Size(count, count8, count10);
    }

    void *operator new(unsigned int, unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
};

// Clear the lowest bit set in the current word and return its number, counted
// from the first word. The caller knows that another bit is left.
inline int TakeElementBit(unsigned int &bits, int &word, const AttachmentSource *source) {
    while (!bits) {
        bits = source->ElementBitsC()[++word];
    }
    unsigned int lowest = bits & -bits;
    bits ^= lowest;
    return word * FLAG_WORD_BITS + BitNumber(lowest);
}

// The numbers of the elements that have a matrix at the pose's offsetC, in order.
struct ElementBitWalk {
    unsigned int bits;              // 0x0 those left in the current word
    int word;                       // 0x4

    ElementBitWalk(const AttachmentSource *source) : bits(source->ElementBitsC()[0]), word(0) {}

    // Passing the members by reference keeps both addresses in registers.
    int Next(const AttachmentSource *source) {
        return TakeElementBit(bits, word, source);
    }
};

struct ServerAttachment {
    Matrix matrix;                  // 0x0
    unsigned long serial;           // 0x40
    ServerContext *context;         // 0x48
    AttachmentRecord *record;       // 0x4C
    Matrix *matrices;               // 0x50
    int *values;                    // 0x54
    AttachmentElement *elements;    // 0x58
    unsigned short length;          // 0x5C
    unsigned short flags;           // 0x5E
    AttachmentSource *pose;         // 0x60
    unsigned int numberFlags[ATTACHMENT_FLAG_WORDS]; // 0x64
    unsigned short flagWords;       // 0x84
    unsigned short index;           // 0x86
    ServerItem3 *nodes;             // 0x88
    Matrix *worlds;                 // 0x8C
    Vector *angles;                 // 0x90
    Vector *position;               // 0x94
    Vector *scale;                  // 0x98
    Vector *unk9C;                  // 0x9C

    ServerAttachment(ServerContext *context, ContextHeader *header);
    ~ServerAttachment();
    void func_001364F0();
    void func_001365A8(ServerItem3 *item);
    void func_00136728();
    void func_00136990(unsigned long next);
    Matrix func_00136BD8(int number);
    void func_00136E48(Matrix *out, const Matrix &root, float limit);
    void func_00137098(int first, int end);
    void func_00137290(Matrix *out, const Matrix &root, float limit);
    void func_00137508(Matrix *out, Matrix *out2, const Matrix &root, float limit);
    void func_00138108(Matrix *out, const Matrix &root);
    int func_00138360(unsigned int hash) const;
    int func_001383A8(Vector point, int number, int parent, Vector *best, Vector *direction);
    int func_001384E8(Vector point, int number, int depth, Vector *best, Vector *direction);
    int func_001385D8(Vector point, int number, int depth, Vector *best, Vector *direction);

    void Update();

    const Matrix &World(int number);

    // Compute just this matrix if the attachment is stale. The copy path
    // in slot 3 of the ball hull is padded at 0013A9C0.
    Matrix WorldCopy(int number) {
        GAME_ASSERT();
        if (serial != D_0029BDF8) {
            return func_00136BD8(number);
        }
        return worlds[number];
    }

    const Matrix &Own() const {
        if (pose->unk18 >= 0) {
            return matrix;
        }
        return matrices[index];
    }

    Matrix Apply(const Matrix &m) const {
        return Multiply(Own(), m);
    }

    int NumberFlag(unsigned int number) const {
        return numberFlags[number / FLAG_WORD_BITS] & (1 << (number % FLAG_WORD_BITS));
    }

    void SetNumberFlag(unsigned int number) {
        numberFlags[number / FLAG_WORD_BITS] |= 1 << (number % FLAG_WORD_BITS);
    }

    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    void operator delete(void *) {}
};

struct Class_002C0620;
struct wadContext;
struct ItemServerRecord;

// The wad loader sets this when it allocates a buffer to assemble the data.
const unsigned int WAD_ENTRY_ALLOCATED = 0x2000;

struct WadEntry {
    unsigned short type;            // 0x0  selects the wad handler
    unsigned short flags;           // 0x2
    int size;                       // 0x4
    char name[24];                  // 0x8

    // Several handlers do this. What 0x1000 means is not known. The loader's
    // release of the buffer tests 0x4000 instead.
    void MarkIfAllocated() {
        if (flags & WAD_ENTRY_ALLOCATED) {
            flags |= 0x1000;
        }
    }
};

struct ServerRecord : ItemRecord {
    unsigned int unk8;              // 0x8
    unsigned int unkC;              // 0xC
    unsigned int magic;             // 0x10

    // File records already have their fields in place.
    ServerRecord() {}

    ServerRecord(unsigned int type, unsigned int id, unsigned int value8,
                 unsigned int valueC, unsigned int value10 = 0) {
        tag = (id << 16) | type;
        headers = 0;
        unk8 = value8;
        unkC = valueC;
        magic = value10;
    }
};

// Groups pass the two extra words on to the default manager.
struct ServerGroupRecord : ServerRecord {
    unsigned int unk14;             // 0x14
    unsigned int unk18;             // 0x18

    // The manager has the same type and id, without the server record flag.
    ServerGroupRecord(unsigned int type, unsigned int value8, unsigned int valueC,
                      unsigned int value14, unsigned int value18)
        : ServerRecord(type, type, value8, valueC), unk14(value14), unk18(value18) {}
};

// The root class of all servers, including wadContext. Slots 16 to 18
// push, pop and return the current server in classes with a stack.
struct Class_002C0978 : ServerItem {
    unsigned int unk14;             // 0x14
    unsigned int unk18;             // 0x18
    unsigned int unk1C;             // 0x1C

    // Read both values through the record accessor before setting the index.
    Class_002C0978(const ServerRecord *record)
        : ServerItem(record->tag), unk14(Record(record)->unkC),
          unk18(Record(record)->unk8), unk1C(~0U) {
    }

    // Defined after its caller, this stays out of line at both uses.
    const ServerRecord *Record(const ServerRecord *record) {
        return record;
    }

    // Install the root table before destroying the item.
    virtual ~Class_002C0978() {}
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual ServerItem *Slot5(ItemHeader *header) = 0;
    virtual int Slot6(ServerItem *item) = 0;
    // Slot3 passes the current item here for its update.
    virtual void Slot7(ServerItem *item) {}
    virtual int Slot8(ServerItem *item) = 0;
    virtual void Slot9(ServerItem *item) = 0;
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data) = 0;
    virtual void Slot11(WadEntry *entry, const ItemHeader *data) = 0;
    virtual void Slot12() = 0;
    virtual void Slot13() = 0;

    // No root record by default.
    virtual ItemHeader *Slot14(int) { return 0; }
    // No default action.
    virtual void Slot15() {}
    // Ignore pushes without a stack.
    virtual void Slot16(ServerItem *object) {}
    // No server to pop.
    virtual Class_002C0978 *Slot17() { return 0; }
    // No current server.
    virtual Class_002C0978 *Slot18() { return 0; }
};

// Slots 6 and 8 count active items without linking them.
struct CountingServer : Class_002C0978 {
    unsigned int unk24;             // 0x24
    unsigned int count;             // 0x28

    CountingServer(const ServerRecord *record) : Class_002C0978(record), count(0) {
        magic.value = record->magic;
    }
    // The destructors of the servers of types 10, 11 and 21 store only the root's
    // table, as with ServerManager.
    virtual ~CountingServer() {}
    // Slots 2, 4 to 6, 8 and 9 remain in assembly. Declaring them inline keeps the
    // compiler from looking elsewhere for the others.
    virtual inline void Slot2();
    virtual inline void Slot4();
    virtual inline ServerItem *Slot5(ItemHeader *header);
    virtual inline int Slot6(ServerItem *item);
    virtual inline int Slot8(ServerItem *item);
    virtual inline void Slot9(ServerItem *item);
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data) { return 0; }
    virtual void Slot11(WadEntry *entry, const ItemHeader *data) {}
    virtual void Slot12() {}
    virtual void Slot13() {}
    virtual ServerItem *Slot19(ItemHeader *header) { return 0; }
    virtual ServerItem *Slot20() { return 0; }
    virtual void Slot21(ServerItem *item) {}
    virtual int Slot22(ServerItem *item, ItemHeader *header) { return 1; }
    virtual int Slot23(ServerItem *item) { return 1; }
    virtual int Slot24(ServerItem *item) { return 1; }
    virtual int Slot25(ServerItem *item) { return 1; }
    virtual ServerItem *Slot26(ItemHeader *header) { return 0; }
};

struct ContextServerManager;

// The server of each item type.
extern Class_002C0978 *D_0032E848[SERVER_TYPE_COUNT];

// The callers match only with the assert, and it aligns the target after the
// call in func_00130E60.
inline Class_002C0978 *ServerOf(unsigned int type) {
    GAME_ASSERT();
    return D_0032E848[type];
}

// Only the order in slot 2 of the groups shows the assert. The type is loaded
// before the array address is formed.
inline void SetServerOf(unsigned int type, Class_002C0978 *server) {
    GAME_ASSERT();
    D_0032E848[type] = server;
}

struct ServerTable {
    Class_002C0978 **servers;       // 0x0
    unsigned int count;             // 0x4
    unsigned int capacity;          // 0x8

    // The array construction loop runs before the tables get their storage.
    ServerTable() {}

    // Allocate and clear all slots, including the unused ones.
    void Init(unsigned int n) {
        servers = new Class_002C0978 *[n];
        capacity = n;
        count = 0;
        for (unsigned int i = 0; i < n; i++) {
            servers[i] = 0;
        }
    }

    // Only the order in Slot22 shows the assert. The base of the servers is
    // added after the new count is stored.
    void Append(Class_002C0978 *server) {
        GAME_ASSERT();
        servers[count++] = server;
    }
};

// The free slots of a table. The stack grows down and is empty at its capacity.
struct ServerIndexStack {
    unsigned int *entries;          // 0x0
    unsigned int top;               // 0x4
    unsigned int capacity;          // 0x8

    // The first stack always has 16 entries. The original loads that number
    // again after the allocation, so it is not an argument like the capacity
    // of the second.
    ServerIndexStack() {
        entries = new unsigned int[SERVER_INDEX_STACK_CAPACITY];
        capacity = SERVER_INDEX_STACK_CAPACITY;
        top = SERVER_INDEX_STACK_CAPACITY;
    }

    // The free slots start empty at the record's capacity.
    ServerIndexStack(unsigned int n) {
        entries = new unsigned int[n];
        capacity = n;
        top = n;
    }

    // The group destroys its stacks in reverse order.
    ~ServerIndexStack() {
        delete[] entries;
    }

    bool Empty() const {
        return top == capacity;
    }

    unsigned int Top() const {
        return entries[top];
    }

    // Only the order in Slot22 shows the assert. The entry is loaded before
    // the new top is computed.
    void Pop() {
        GAME_ASSERT();
        top++;
    }

    // Only the order in Slot23 shows the assert. The table's slot is cleared
    // before the top is loaded.
    void Push(unsigned int index) {
        GAME_ASSERT();
        entries[--top] = index;
    }
};

// The current servers, innermost last.
struct ServerObjectStack {
    Class_002C0978 *objects[32];    // 0x0
    int top;                        // 0x80

    // Start without a current server.
    ServerObjectStack() : top(-1) {}

    // Only the order in Slot16 shows the assert. The top is loaded before
    // the first child link.
    void Push(Class_002C0978 *server) {
        GAME_ASSERT();
        objects[++top] = server;
    }

    // Only the order in Slot22 shows the assert. The top is loaded before the
    // pool of the list nodes.
    Class_002C0978 *Top() const {
        GAME_ASSERT();
        return objects[top];
    }

    // A read from an empty stack gives null.
    Class_002C0978 *Current() const {
        return top < 0 ? 0 : Top();
    }

    // Even a pop from an empty stack decrements the index.
    Class_002C0978 *Pop() {
        Class_002C0978 *server = Current();
        top--;
        return server;
    }
};

// Dispatch records and items through the current table of wad servers.
struct Class_002C07E0 : Class_002C0978 {
    ServerTable *tables;            // 0x24
    ServerIndexStack indices;       // 0x28
    ServerIndexStack freeIndices;   // 0x34
    unsigned int tableCount;        // 0x40
    int index;                      // 0x44

    // The group clears the slots again after the table's own initialisation.
    Class_002C07E0(const ServerRecord *record)
        : Class_002C0978(record), freeIndices(record->unk8), tableCount(1) {
        tables = new ServerTable[tableCount];
        index = 0;
        for (unsigned int i = 0; i < tableCount; i++) {
            tables[i].Init(unk14);
            for (unsigned int j = 0; j < unk14; j++) {
                // Only the order shows the assert. The loop limit is copied
                // after the zero test.
                GAME_ASSERT();
                tables[i].servers[j] = 0;
            }
        }
    }

    ServerTable &Table() {
        return tables[index];
    }

    // The padded targets in Slot14 of Class_002C3120 show the assert. Slot20
    // reads the item's slot before computing the address of the table.
    Class_002C0978 *ServerAt(unsigned int slot) {
        GAME_ASSERT();
        return Table().servers[slot];
    }

    // Only the two index stacks release storage here.
    virtual inline ~Class_002C07E0();
    // Register the group by id.
    virtual void Slot2() {
        SetServerOf(id, this);
    }
    // No update by default.
    virtual void Slot3() {}
    // Release each table's array of servers.
    virtual void Slot4() {
        for (unsigned int i = 0; i < tableCount; i++) {
            delete[] tables[i].servers;
        }
    }
    // Create the item on the server selected by its header.
    virtual ServerItem *Slot5(ItemHeader *header) {
        return ServerAt(Slot19(header))->Slot5(header);
    }
    // Activate the item on its own server.
    virtual int Slot6(ServerItem *item) { return Slot20(item)->Slot6(item); }
    // Forward the update to the item's server.
    virtual void Slot7(ServerItem *item) { Slot20(item)->Slot7(item); }
    // Stop the item on its server.
    virtual int Slot8(ServerItem *item) { return Slot20(item)->Slot8(item); }
    // Release the item on its server.
    virtual void Slot9(ServerItem *item) { Slot20(item)->Slot9(item); }
    // The data header selects the server that makes the record.
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data) {
        return ServerAt(Slot19(data))->Slot10(entry, data);
    }
    // Forward both arguments to the same server.
    virtual void Slot11(WadEntry *entry, const ItemHeader *data) {
        ServerAt(Slot19(data))->Slot11(entry, data);
    }
    virtual unsigned int Slot19(const ItemHeader *header) = 0;
    // Look up the server by the item's index.
    virtual Class_002C0978 *Slot20(ServerItem *item) {
        return ServerAt(item->unk6);
    }
    // No default result.
    virtual int Slot21() { return 0; }

    // Use a free slot before extending the table.
    unsigned int TakeIndex(int &reuse) {
        if (freeIndices.Empty()) {
            reuse = 0;
            return Table().count;
        }
        unsigned int slot = freeIndices.Top();
        freeIndices.Pop();
        reuse = 1;
        return slot;
    }

    unsigned int Add(Class_002C0978 *server) {
        int reuse;
        unsigned int slot = TakeIndex(reuse);
        if (!reuse) {
            Table().Append(server);
        } else {
            Table().servers[slot] = server;
        }
        return slot;
    }

    // Only the order in Slot23 shows the assert. The slot is loaded before the
    // group's address.
    void Remove(unsigned int slot) {
        GAME_ASSERT();
        Table().servers[slot] = 0;
        freeIndices.Push(slot);
    }

    Class_002C0978 *Lookup(ServerItem *item) {
        ServerTable *table = &tables[index];
        // Slot24 has a padded loop tail and reads the item index only
        // after computing the address of the table.
        GAME_ASSERT();
        return table->servers[item->unk6];
    }
};

struct ItemServerManager;

// The base of the script group. It repeats Class_002C2F80 with another type of manager.
struct Class_002C2A78 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    // Save the defaults for the manager created by Slot2.
    Class_002C2A78(const ServerGroupRecord *record)
        : Class_002C07E0(record) {
        unkD0 = record->unk18;
        unkCC = record->unk14;
        defaultIndex = 0;
        magic.value = record->magic;
    }

    // Slot2 installs the manager in this slot.
    Class_002C0978 *DefaultServer() {
        return ServerAt(defaultIndex);
    }

    // Install this table before calling the group destructor.
    virtual inline ~Class_002C2A78();
    virtual inline void Slot2();
    // Update through the default manager.
    virtual void Slot3() { DefaultServer()->Slot3(); }
    // Suspend through the default manager.
    virtual void Slot12() { DefaultServer()->Slot12(); }
    // Resume through the default manager.
    virtual void Slot13() { DefaultServer()->Slot13(); }
    // Ask the current server or the default manager for a record.
    virtual ItemHeader *Slot14(int useDefault) {
        if (useDefault) {
            return DefaultServer()->Slot14(0);
        }
        return ServerAt(objects.Top()->unk1C)->Slot14(0);
    }
    // Make the server current.
    virtual void Slot16(ServerItem *object) {
        objects.Push(static_cast<Class_002C0978 *>(object));
    }
    // Restore the preceding server.
    virtual Class_002C0978 *Slot17() { return objects.Pop(); }
    // Return null when the stack is empty.
    virtual Class_002C0978 *Slot18() { return objects.Current(); }
    // Only server records go to the default manager.
    virtual unsigned int Slot19(const ItemHeader *header) {
        if (header->tag & (SERVER_RECORD_FLAG << 16)) {
            return defaultIndex;
        }
        return objects.Top()->unk1C;
    }
    virtual ItemServerManager *Slot22() = 0;
};

struct Class_002C3040;

// The base of the sound server's group, the emitters' group and the group of type 12.
// It repeats Class_002C3120 with another type of manager. Both were probably
// instances of one template over that type. The tools refuse templates, so the
// code is repeated.
struct Class_002C2F80 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    // Save the defaults for the manager created by Slot2.
    Class_002C2F80(const ServerGroupRecord *record)
        : Class_002C07E0(record) {
        unkD0 = record->unk18;
        unkCC = record->unk14;
        defaultIndex = 0;
        magic.value = record->magic;
    }

    // Slot2 installs the manager in this slot.
    Class_002C0978 *DefaultServer() {
        return ServerAt(defaultIndex);
    }

    // Install this table before calling the group destructor.
    virtual inline ~Class_002C2F80();
    virtual inline void Slot2();
    // Update through the default manager.
    virtual void Slot3() { DefaultServer()->Slot3(); }
    // Suspend through the default manager.
    virtual void Slot12() { DefaultServer()->Slot12(); }
    // Resume through the default manager.
    virtual void Slot13() { DefaultServer()->Slot13(); }
    // Ask the current server or the default manager for a record.
    virtual ItemHeader *Slot14(int useDefault) {
        if (useDefault) {
            return DefaultServer()->Slot14(0);
        }
        return ServerAt(objects.Top()->unk1C)->Slot14(0);
    }
    // Make the server current.
    virtual void Slot16(ServerItem *object) {
        objects.Push(static_cast<Class_002C0978 *>(object));
    }
    // Restore the preceding server.
    virtual Class_002C0978 *Slot17() { return objects.Pop(); }
    // Return null when the stack is empty.
    virtual Class_002C0978 *Slot18() { return objects.Current(); }
    // Only server records go to the default manager.
    virtual unsigned int Slot19(const ItemHeader *header) {
        if (header->tag & (SERVER_RECORD_FLAG << 16)) {
            return defaultIndex;
        }
        return objects.Top()->unk1C;
    }
    virtual Class_002C3040 *Slot22() = 0;
};

// The current servers and the slot of the default manager.
struct Class_002C3120 : Class_002C07E0 {
    ServerObjectStack objects;      // 0x48
    unsigned int unkCC;             // 0xCC
    unsigned int unkD0;             // 0xD0
    unsigned int defaultIndex;      // 0xD4

    // Save the defaults for the manager created by Slot2.
    Class_002C3120(const ServerGroupRecord *record)
        : Class_002C07E0(record) {
        unkD0 = record->unk18;
        unkCC = record->unk14;
        defaultIndex = 0;
        magic.value = record->magic;
    }

    // Slot2 installs the manager in this slot.
    Class_002C0978 *DefaultServer() {
        return ServerAt(defaultIndex);
    }

    // Install this table before calling the group destructor.
    virtual inline ~Class_002C3120();
    virtual inline void Slot2();
    // Update through the default manager.
    virtual void Slot3() { DefaultServer()->Slot3(); }
    // Suspend through the default manager.
    virtual void Slot12() { DefaultServer()->Slot12(); }
    // Resume through the default manager.
    virtual void Slot13() { DefaultServer()->Slot13(); }
    // Ask the current server or the default manager for a record.
    virtual ItemHeader *Slot14(int useDefault) {
        if (useDefault) {
            return DefaultServer()->Slot14(0);
        }
        return ServerAt(objects.Top()->unk1C)->Slot14(0);
    }
    // Make the server current.
    virtual void Slot16(ServerItem *object) {
        objects.Push(static_cast<Class_002C0978 *>(object));
    }
    // Restore the preceding server.
    virtual Class_002C0978 *Slot17() { return objects.Pop(); }
    // Return null when the stack is empty.
    virtual Class_002C0978 *Slot18() { return objects.Current(); }
    // Only server records go to the default manager.
    virtual unsigned int Slot19(const ItemHeader *header) {
        if (header->tag & (SERVER_RECORD_FLAG << 16)) {
            return defaultIndex;
        }
        return objects.Top()->unk1C;
    }
    virtual ContextServerManager *Slot22() = 0;
};

// The type 1 server keeps the current context here.
struct Class_002C0480 : Class_002C3120 {
    ServerContext *current;         // 0xD8

    Class_002C0480(const ServerGroupRecord *record);
    ListInstance *func_00136050(unsigned int index);
    void func_00136260(ListInstance *item);
    void func_001362B0(ListInstance *item);

    // Install the context group table before the base destructor runs.
    virtual ~Class_002C0480() {}
    virtual void Slot3();
    virtual inline void Slot16(ServerItem *object);
    virtual inline Class_002C0978 *Slot17();
    virtual inline ContextServerManager *Slot22();
};

// This list owns its nodes, unlike the tree that links the items directly.
struct ServerItemNode : RenderLink {
    ServerItem *item;               // 0x8

    // The padded shared store in Slot22 of the script manager shows the assert.
    void InsertAfter(RenderLink *pos) {
        RenderLink *after = pos->next;
        GAME_ASSERT();
        pos->next = this;
        prev = pos;
        next = after;
        after->prev = this;
    }
};

// Slot23 of the server managers stores each link through a pointer to the
// iterator but reads it from the stack, so the links come from accessors.
struct ServerItemListIterator {
    ServerNodeHead *head;           // 0x0
    RenderLink *current;            // 0x4

    RenderLink *First() const {
        return head->next;
    }

    RenderLink *Next() const {
        return current->next;
    }

    // Only the order shows the assert. Slot24 of the context server stores the
    // head before loading its first link. The other walks match only without it.
    ServerItemListIterator(ServerNodeList *list) {
        GAME_ASSERT();
        head = &list->head;
        current = First();
    }

    ServerItemListIterator(ServerNodeHead *list) {
        head = list;
        current = First();
    }

    bool Done() const {
        return current == head;
    }

    void Advance() {
        current = Next();
    }
};

// Child servers and emitter servers use the same pool and list operations.
struct ServerItemList {
    ServerNodeHead head;            // 0x0

    // Inline the empty head into each list's implicit constructor.
    ServerItemList() {}

    // Advance before the pool overwrites the link.
    void Clear() {
        ServerItemListIterator it(&head);
        while (!it.Done()) {
            RenderLink *node = it.current;
            it.Advance();
            func_0013DB18(D_002C7910.pool, node);
        }
        head.Reset();
    }

    // The padded shared tail in Slot22 of the script manager shows the assert.
    void PushFront(ServerItem *item) {
        ServerItemNode *node = static_cast<ServerItemNode *>(func_0013DA10(D_002C7910.pool));
        node->next = 0;
        node->prev = 0;
        node->item = item;
        node->InsertAfter(&head);
        GAME_ASSERT();
    }

    void PushBack(ServerItem *item) {
        ServerItemNode *node = static_cast<ServerItemNode *>(func_0013DA10(D_002C7910.pool));
        node->next = 0;
        node->prev = 0;
        node->item = item;
        node->InsertBefore(&head);
    }

    bool Empty() {
        return head.Empty();
    }

    // The list must not be empty.
    ServerItem *First() const {
        return static_cast<ServerItemNode *>(head.next)->item;
    }

    // Null if the item is not in the list.
    ServerItemNode *Find(ServerItem *item) {
        for (RenderLink *link = head.next; link != &head; link = link->next) {
            ServerItemNode *node = static_cast<ServerItemNode *>(link);
            if (node->item == item) {
                return node;
            }
        }
        return 0;
    }

    // The original does not test the result of the search, so the item must be
    // in the list.
    void Remove(ServerItem *item) {
        ServerItemNode *node = Find(item);
        node->Unlink();
        func_0013DB18(D_002C7910.pool, node);
    }
};

// The child server list has its own out-of-line constructor.
struct ServerItemListBase : ServerItemList {
    ~ServerItemListBase() {
        Clear();
    }
};

// The context counterparts of ItemStack and ItemTree.
struct InstanceStack {
    ListInstance *entries[SERVER_NODE_STACK_CAPACITY]; // 0x0
    int top;                        // 0x40

    InstanceStack() : top(-1) {}

    // Only the order shows the assert. Slot2 stores the root's list
    // before reading the stack index.
    void Push(ListInstance *instance) {
        GAME_ASSERT();
        entries[++top] = instance;
    }

    // Only the order in func_001362B0 shows the assert. The decrement
    // precedes the restore of the return address.
    void Pop() {
        GAME_ASSERT();
        top--;
    }
};

struct InstanceTree {
    ItemHeader *record;             // 0x0
    ListInstance *root;             // 0x4
    InstanceStack stack;            // 0x8
    unsigned int count;             // 0x4C

    InstanceTree() {}

    // The root starts with an empty child list.
    void Init(ItemHeader *header) {
        record = header;
        root = new ListInstance(static_cast<ServerHeader *>(record));
        root->nodes = new ServerNodeList;
        stack.Push(root);
    }
};

// Start at the root again without constructing the stack's entries again.
// func_00134C20 walks its tree twice with one iterator.
inline void ServerTreeIterator::Init(InstanceTree &tree) {
    skipChildren = false;
    stack.top = -1;
    ServerNodeList *list = tree.root->nodes;
    Start(list ? &list->head : 0);
}

// Read the root after constructing the iterator stack, as in Slots 12 and 13.
inline ServerTreeIterator::ServerTreeIterator(InstanceTree &tree) {
    ServerNodeList *list = tree.root->nodes;
    Start(list ? &list->head : 0);
}

// The counterpart of ItemServer for instances linked through separate nodes.
struct InstanceServer : Class_002C0978 {
    InstanceTree tree;              // 0x24

    // ItemServer sets the same three fields in the opposite order.
    InstanceServer(const ServerRecord *record) : Class_002C0978(record) {
        tree.count = 0;
        tree.root = 0;
        magic.value = record->magic;
    }

    // Create the initial parent from the server's default record.
    virtual void Slot2() { tree.Init(Slot14(0)); }
    virtual inline ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    // No default action.
    virtual void Slot11(WadEntry *, const ItemHeader *) {}
    // Transfer bit 0x20 into the skip flag without clearing an existing skip.
    virtual void Slot12() {
        for (ServerTreeIterator it(tree); it.More(); it.Advance()) {
            ListInstance *instance = it.Get();
            instance->flags |= (instance->flags >> 1) & SERVER_ITEM_SKIP_UPDATE;
        }
    }
    // Resume updates for every instance.
    virtual void Slot13() {
        for (ServerTreeIterator it(tree); it.More(); it.Advance()) {
            it.Get()->flags &= ~SERVER_ITEM_SKIP_UPDATE;
        }
    }
    virtual inline LinkedItem *Slot19(ItemHeader *header);
    // No instance by default.
    virtual LinkedItem *Slot20() { return 0; }
    virtual inline void Slot21(LinkedItem *item);
    // Record the server index, as in ItemServer.
    virtual int Slot22(LinkedItem *item, ItemHeader *header) {
        unsigned int index = unk1C;
        item->unk6 = index;
        return 1;
    }
    virtual inline int Slot23(LinkedItem *item);
    virtual inline int Slot24(LinkedItem *item);
    virtual inline int Slot25(LinkedItem *item);
    // Slot5 tries this before creating a new instance.
    virtual LinkedItem *Slot26(ItemHeader *header) { return 0; }
};

// The server for a tree of instances in one wad, like Class_002C2B38 for items.
struct Class_002C0700 : InstanceServer {
    unsigned int references;        // 0x74
    unsigned int starts;            // 0x78
    ItemServerRecord *record;       // 0x7C
    ServerItemListBase list;        // 0x80 Child servers
    wadContext *wad;                // 0x88

    Class_002C0700(const ServerRecord *record) : InstanceServer(record) {
        id = record->tag;
        unk6 = 0xFFFF;
        references = 1;
        starts = 0;
    }

    virtual ~Class_002C0700() {}
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
};

typedef void (*ContextServerCallback)(Class_002C0620 *, ServerEvent *, void *);

// The context server. The wad shares its three pools between servers.
struct Class_002C0620 : Class_002C0700 {
    Pool *contexts;                 // 0x8C
    Pool *attachments;              // 0x90
    Pool *nodeLists;                // 0x94
    unsigned int unk98;             // 0x98
    ContextServerCallback unk9C;    // 0x9C
    void *unkA0;                    // 0xA0

    Class_002C0620(const ServerRecord *record);
    virtual void Slot3();
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ItemHeader *Slot14(int);
    virtual LinkedItem *Slot19(ItemHeader *header);
    virtual void Slot21(LinkedItem *item);
    virtual int Slot22(LinkedItem *item, ItemHeader *header);
    virtual int Slot23(LinkedItem *item);
    virtual int Slot24(LinkedItem *item);
    virtual int Slot25(LinkedItem *item);

    void func_00134980(unsigned int bits, unsigned int mask);
    unsigned int func_001349E8();
    void func_00134A40(ContextServerCallback callback, void *data);
    void func_00134A50(ServerEvent *event);
    ListInstance *func_00134A88(wadContext *wad, unsigned short id);
    void func_00134C20();
    void func_00135358();
};

// The type 1 server.
inline Class_002C0480 *ContextServer() {
    return static_cast<Class_002C0480 *>(ServerOf(CONTEXT_SERVER_TYPE));
}

// It finds the server of the wad a context comes from. As a method of the
// group this would leave a copy that the game lacks (docs/units.md).
inline Class_002C0620 *ContextServerOf(ServerItem *item) {
    return static_cast<Class_002C0620 *>(ContextServer()->Slot20(item));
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

    ServerContext(ServerHeader *header, Class_002C0620 *server);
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

    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    void operator delete(void *) {}
};

extern "C" void func_00131288(ServerContext *context, LinkedItem *item);

// Items can also be destroyed after their owner has removed them.
inline LinkedItem::~LinkedItem() {
    if (owner) {
        func_00131288(owner, this);
    }
}

// Define this after LinkedItem so its destructor inlines into HeaderItem.
inline ListInstance::~ListInstance() {
    if (nodes) {
        delete nodes;
    }
}

// Only the later ItemWithList destructor inlines this one.
inline HeaderItem::~HeaderItem() {}

inline ServerContext *ServerNodeIterator::Context() const {
    return static_cast<ServerContext *>(Instance());
}

// In the last loop of func_00134C20 the store at 0x10 precedes the load
// from the context array. A ServerContext pointer gives that aliasing.
struct ServerEvent {
    short type;                     // 0x0
    unsigned int unk4;              // 0x4
    unsigned int unk8;              // 0x8
    unsigned int unkC;              // 0xC
    ServerContext *unk10;           // 0x10

    ServerEvent(short type) : type(type), unk4(0), unk8(0), unkC(0), unk10(0) {}
};

// func_001007C8 collects the results of virtual calls on the item's nodes.
struct ServerResult {
    char pad0[0x38];                // 0x0
    unsigned int unk38;             // 0x38
    unsigned int unk3C;             // 0x3C
};

// ee-gcc needs a constructor declared in each class derived from HeaderItem.
// The signatures of the three below are unknown. Theirs are copied from the base.
struct ServerItem3 : HeaderItem {
    RenderLink head;                // 0x20
    char pad28[0x14];               // 0x28
    float unk3C;                    // 0x3C

    ServerItem3(ItemHeader *header);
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
extern "C" void func_00101888(ServerItem3 *item);
extern "C" void func_0014EF60(Class_002C0978 *server, int, int);
extern "C" void func_00111168(AttachmentNodeBase *node, ServerAttachment *attachment);
extern "C" void func_0011F5A8(Class_002C0978 *server, ServerContext *context, ServerEvent *event);
extern "C" void func_0011F870(Class_002C0978 *server, ServerContext *context);
extern "C" void func_00136870(Vector *x, Vector *y, Vector *z, Vector *w, unsigned int flags);
extern "C" void func_00156B00(LinkedItem *item);
extern "C" void func_00156BD0(LinkedItem *item);
extern "C" void func_0015BAB8(LinkedItem *item);
extern "C" void func_002323F8(ServerContext *context, ServerInstance *instance);
extern "C" void func_002324D8(ServerContext *context, ServerInstance *instance);

// Only the instruction order shows the assert.
inline void ServerAttachment::Update() {
    GAME_ASSERT();
    // func_00134C20 reads the global before the attachment's serial.
    unsigned long current = D_0029BDF8;
    if (serial != current) {
        func_00136990(current);
    }
}

// The matrix of one number, brought up to date.
inline const Matrix &ServerAttachment::World(int number) {
    Update();
    return worlds[number];
}

// The factor of the first object of the item's first node, or 1.
extern "C" float func_001019E0(ServerItem3 *item);

#endif
