#ifndef GAME_SERVERCONTEXT_H
#define GAME_SERVERCONTEXT_H

#include "game/assert.h"
#include "game/heap.h"
#include "game/packet.h"

// These names are ours and describe only the structure of the objects.
const unsigned int SERVER_LIST_COUNT = 13;
const unsigned int SERVER_RESULT_CAPACITY = 128;
const unsigned int SERVER_ITEM_MAGIC = 0xDEADBEEF;

struct ServerContext;
struct ServerEvent;

extern unsigned int D_0032EC58[];
extern unsigned long D_0029BDF8;

struct ServerHeaderParts {
    unsigned short unk0;            // 0x0
    unsigned short type;            // 0x2
};

union ServerHeaderTag {
    unsigned int word;              // 0x0
    ServerHeaderParts parts;        // 0x0
};

struct ServerHeader {
    ServerHeaderTag tag;            // 0x0
    char pad4[4];                   // 0x4
    ServerHeader *sub;              // 0x8
    char padC[8];                   // 0xC
    unsigned int count;             // 0x14
    char pad18[0xE];                // 0x18
    unsigned short unk26;           // 0x26
    char pad28[0x30];               // 0x28
    float time;                     // 0x58
    unsigned short index;           // 0x5C
    char pad5E[6];                  // 0x5E
    ServerContext *context;         // 0x64

    bool HasType(unsigned int type) const {
        return (tag.parts.type & 0xFFF) == type;
    }

    bool IsType(unsigned int type) const {
        return ((tag.word & 0x0FFFFFFF) >> 16) == type;
    }
};

struct ServerMagic {
    unsigned int value;             // 0x0

    ServerMagic() {
        value = SERVER_ITEM_MAGIC;
    }
    ~ServerMagic() {}
};

// The magic member gives ServerItem a nontrivial implicit destructor.
struct ServerItem {
    unsigned short type;            // 0x0
    unsigned short id;              // 0x2
    unsigned short flags;           // 0x4
    unsigned short unk6;            // 0x6
    int unk8;                       // 0x8
    int unkC;                       // 0xC
    ServerMagic magic;              // 0x10
};

struct ServerLink {
    ServerLink *next;               // 0x0
};

struct ServerHeadBase : ServerLink {
    ServerHeadBase() {
        next = 0;
    }
};

struct ServerHead : ServerHeadBase {};

struct LinkedItem : ServerItem, ServerLink {
    ServerContext *owner;           // 0x18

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
    ServerHeader *header;           // 0x1C

    ServerHeader *func_00239260() const;
};

typedef float ServerMatrix[4][4] __attribute__((aligned(16)));

struct ServerInstance : HeaderItem {
    ServerMatrix matrix;            // 0x20
    short number;                   // 0x60
    short unk62;                    // 0x62
    unsigned long serial;           // 0x68

    void SetNumber(short value) {
        unsigned long next = ++D_0029BDF8;
        number = value;
        serial = value == -1 ? next : 0;
    }

    void operator delete(void *p) {
        func_0013DB98(p);
    }
};

struct PlacedInstance : ServerInstance {
    ServerMatrix matrix70;          // 0x70

    PlacedInstance(ServerHeader *header);
};

struct ServerNodeIterator {
    RenderLink *head;               // 0x0
    RenderLink *current;            // 0x4

    ServerNodeIterator(RenderLink *list) {
        head = list;
        current = list->next;
    }

    bool Done() const {
        return current == head;
    }

    void Advance() {
        current = current->next;
    }
};

struct ServerNodeListBase {
    RenderLink head;                // 0x0

    ServerNodeListBase() {
        head.next = &head;
        head.prev = &head;
    }

    // Advance before the pool overwrites the link.
    void Clear() {
        ServerNodeIterator it(&head);
        while (!it.Done()) {
            RenderLink *node = it.current;
            it.Advance();
            func_0013DB18(D_002C7910, node);
        }
        head.next = &head;
        head.prev = &head;
    }

    ~ServerNodeListBase() {
        Clear();
    }
};

struct ServerNodeList : ServerNodeListBase {};

struct ListInstance : PlacedInstance {
    unsigned int unkB0;             // 0xB0
    ServerNodeList *nodes;          // 0xB4

    ListInstance(ServerHeader *header);
    ~ListInstance();
};

struct ServerAttachment {
    char pad0[0x54];                // 0x0
    int *values;                    // 0x54
    char pad58[4];                  // 0x58
    unsigned short length;          // 0x5C
    unsigned short flags;           // 0x5E

    ServerAttachment(ServerContext *context, ServerHeader *header);
    ~ServerAttachment();

    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    void operator delete(void *) {}
};

struct Server;

struct ServerBase {
    char pad0[0x20];                // 0x0

    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual void Slot5();
    virtual void Slot6();
    virtual void Slot7();
    virtual void Slot8();
    virtual void Slot9();
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();
    virtual void Slot13();
    virtual void Slot14();
    virtual void Slot15();
    virtual void Slot16();
    virtual void Slot17();
    virtual void Slot18();
    virtual void Slot19();
    virtual Server *Slot20(ServerContext *context);
};

struct Server : ServerBase {
    char pad24[0x68];               // 0x24
    Pool *contexts;                 // 0x8C
    Pool *attachments;              // 0x90
    Pool *nodeLists;                // 0x94
};

extern Server *D_0032E84C;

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
        return lists[D_0032EC58[type]];
    }

    LinkedItem *First(unsigned int type) {
        ServerIterator it(List(type));
        if (!it.Done()) {
            return it.Get();
        }
        return 0;
    }

    void func_001309C0(int flag);
    void func_00131570(ServerInstance *instance);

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

struct ServerItem3 : HeaderItem {
    RenderLink head;                // 0x20
    char pad28[0x14];               // 0x28
    float unk3C;                    // 0x3C
};

struct ServerItem4;
typedef void (*ServerItemCallback)(ServerItem4 *);

struct ServerItem4 : HeaderItem {
    char pad20[0x1C];               // 0x20
    ServerItemCallback callback;    // 0x3C
};

struct ServerItem30 : HeaderItem {
    char pad20[0x58];               // 0x20

    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
};

struct ServerEventQueue;
extern ServerEventQueue *D_0032E89C;

extern "C" void func_001005D0(ServerItem3 *item, float time);
extern "C" unsigned int func_001007C8(ServerItem3 *item, unsigned int index, ServerResult **buffer,
                                      unsigned int capacity, int arg4, int arg5);
extern "C" void func_00100B78(ServerItem3 *item, int arg1, int arg2);
extern "C" void func_0011F5A8(ServerEventQueue *queue, ServerContext *context, ServerEvent *event);
extern "C" void func_00130D28(ServerContext *context);
extern "C" void func_001365A8(ServerAttachment *attached, ServerItem3 *item);
extern "C" void func_00136728(ServerAttachment *attached);
extern "C" void func_0013EBD0(LinkedItem *item);
extern "C" void func_00156BD0(LinkedItem *item);
extern "C" void func_001707B8(LinkedItem *item);
extern "C" void func_002324D8(ServerContext *context, ServerInstance *instance);

#endif
