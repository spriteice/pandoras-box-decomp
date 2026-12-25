#ifndef GAME_SERVERITEM4_H
#define GAME_SERVERITEM4_H

#include "game/libc.h"
#include "game/serverContext.h"

struct ServerItem4;
struct ScriptMirror;
typedef void (*ServerItemCallback)(ServerItem4 *);

extern "C" void func_00131AB0(ServerItem4 *item);
extern ServerItem4 *D_0029BE04;

const unsigned int SCRIPT_SERVER_TYPE = 4;
const unsigned int SCRIPT_WORD_COUNT = 4;
const unsigned int SCRIPT_BYTECODE = 1;
const unsigned int SCRIPT_OFFSET_TABLE = 8;
const unsigned int SCRIPT_RUN_ON_CREATE = 0x10;

struct ScriptCode;
extern "C" void func_0016F160(ScriptCode *script, const char *code);
extern "C" int func_0016F1D8(ScriptCode *script, const char *code, int arg2);

struct ScriptCode {
    const char *code;               // 0x0

    ScriptCode(const char *code) {
        func_0016F160(this, code);
    }
};

// The variable-length script data follows this header.
struct ScriptFile : ItemHeader {
    char name[24];                  // 0x4
    unsigned short interval;        // 0x1C
    unsigned short value;           // 0x1E
    unsigned short flags;           // 0x20
    unsigned short arg;             // 0x22
};

struct ScriptData {
    unsigned int count;             // 0x0
    unsigned int offsets[1];        // 0x4

    // Only a reference gives the original's operand order where the offset is
    // added to the base.
    const unsigned int &Offset(unsigned int index) const {
        return offsets[index];
    }
};

// SCRIPT_BYTECODE selects the code pointer in place of a native callback.
union ScriptEntryPoint {
    ServerItemCallback create;      // 0x0
    const char *code;               // 0x0
};

struct ScriptRecord : ItemHeader {
    ServerHeader **unk4;            // 0x4
    unsigned short unk8;            // 0x8
    unsigned short unkA;            // 0xA
    unsigned int unkC[SCRIPT_WORD_COUNT]; // 0xC
    ScriptEntryPoint entry;         // 0x1C
    unsigned short unk20;           // 0x20
    unsigned short options;         // 0x22
    char *unk24;                    // 0x24
    unsigned int unk28;             // 0x28
    unsigned int unk2C;             // 0x2C

    // The root uses the defaults. Slot10 supplies the callback, the four
    // halfwords and the data from the script file. The record owns a copy.
    ScriptRecord(ServerItemCallback create = 0, unsigned short value = 0,
                 unsigned short interval = 0, unsigned short flags = 0,
                 unsigned short arg = 0, const void *data = 0,
                 unsigned int size = 0, unsigned int tableSize = 0) {
        unk4 = 0;
        tag = SCRIPT_SERVER_TYPE;
        unk8 = value;
        unkA = interval;
        options = flags;
        unk20 = arg;
        entry.create = create;
        for (unsigned int i = 0; i < SCRIPT_WORD_COUNT; i++) {
            unkC[i] = 0;
        }
        if (data && size) {
            unk24 = new char[size];
            unk28 = size;
            unk2C = tableSize;
            func_00289294(unk24, data, size);
        } else {
            unk24 = 0;
            unk28 = 0;
            unk2C = 0;
        }
    }
};

struct AttachmentPart {
    char pad0[8];                   // 0x0
    int flags;                      // 0x8
    unsigned int count;             // 0xC
    char pad10[0x20];               // 0x10
    unsigned int offsets[1];        // 0x30

    int HasData() const;
    void *Data(unsigned int index);
};

// The common base of the objects linked by func_00117918.
struct Class_002BFA28 : RenderLink {
    char pad8[0x50];                // 0x8

    virtual ~Class_002BFA28();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4() = 0;
    virtual void Slot5() = 0;
    virtual void Slot6();
    virtual void Slot7();
};

extern "C" Class_002BFA28 *func_00107598(AttachmentNodeBase *node, void *data, int arg2);

// Items supply their own links. Slot8 moves the cursor off a removed item.
struct ItemList : RenderLink {
    RenderLink *cursor;             // 0x8

    // An empty list points all three links at the head.
    ItemList() {
        next = this;
        prev = this;
        cursor = this;
    }
};

// The list head belongs to the item. The links belong to the entries.
struct ItemWithList : HeaderItem {
    ItemWithList *parent;           // 0x20
    ItemList *nodes;                // 0x24

    ItemWithList(ItemHeader *h) : HeaderItem(h), parent(0), nodes(0) {}
    ~ItemWithList();
};

struct ServerItem4 : ItemWithList {
    unsigned short unk28;           // 0x28
    short unk2A;                    // 0x2A
    ServerItemCallback unk2C;       // 0x2C
    ServerItemCallback unk30;       // 0x30
    ServerItemCallback unk34;       // 0x34
    ServerItemCallback unk38;       // 0x38
    ServerItemCallback callback;    // 0x3C
    ScriptCode *script;             // 0x40
    unsigned short options;         // 0x44
    unsigned short unk46;           // 0x46
    int unk48;                      // 0x48
    ScriptMirror *unk4C;            // 0x4C
    char *unk50;                    // 0x50
    unsigned int unk54;             // 0x54
    unsigned int unk58;             // 0x58
    ServerItem3 *sub;               // 0x5C
    unsigned int unk60[SCRIPT_WORD_COUNT]; // 0x60

    ServerItem4(ScriptRecord *record);
    ~ServerItem4();
    void *DataAt(unsigned int index);
    void Run();

    // The server owns the pool and returns the storage in Slot21.
    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    void operator delete(void *) {}
};

struct ItemStack {
    ItemWithList *entries[SERVER_NODE_STACK_CAPACITY]; // 0x0
    int top;                        // 0x40

    ItemStack() : top(-1) {}

    // Only the order shows the assert. Slot2 finishes setting up the
    // list before loading the stack index.
    void Push(ItemWithList *item) {
        GAME_ASSERT();
        entries[++top] = item;
    }
};

struct ItemTree {
    ItemHeader *record;             // 0x0
    ItemWithList *root;             // 0x4
    ItemStack stack;                // 0x8
    unsigned int count;             // 0x4C

    ItemTree() {}

    // The root has a list even before any children are added.
    void Init(ItemHeader *header) {
        record = header;
        root = new ItemWithList(record);
        root->nodes = new ItemList;
        stack.Push(root);
    }
};

// The entries are the items themselves, linked through their second base.
struct ItemTreeIterator : TreeIteratorBase {
    // Visit the root's children without visiting the root itself.
    ItemTreeIterator(ItemTree &tree) {
        Start(tree.root->nodes);
    }

    // Recover the enclosing item from its link.
    ItemWithList *Get() {
        return static_cast<ItemWithList *>(stack.Top().current);
    }

    // The same steps as in ServerTreeIterator. No version tried with one
    // shared body gives the original code. Only the order shows the assert.
    // Slots 12 and 13 store the item flags before reading skipChildren.
    void Advance() {
        GAME_ASSERT();
        ServerNodeIterator *it = &stack.Top();
        ItemList *list = Get()->nodes;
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

// The item counterpart of the base beneath Class_002C0700. Its implicit
// destructor inlines the root destructor without installing another table.
struct ItemServer : Class_002C0978 {
    ItemTree tree;                  // 0x24

    ItemServer(const ServerRecord *record) : Class_002C0978(record) {
        magic.value = record->magic;
        tree.root = 0;
        tree.count = 0;
    }

    // Create the initial parent from the server's default record.
    virtual void Slot2() { tree.Init(Slot14(0)); }
    // The script server overrides the inline defaults left in assembly.
    virtual inline ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data);
    // No default action.
    virtual void Slot11() {}
    // Transfer bit 0x20 into the skip flag without clearing an existing skip.
    virtual void Slot12() {
        for (ItemTreeIterator it(tree); it.More(); it.Advance()) {
            ItemWithList *item = it.Get();
            item->flags |= (item->flags >> 1) & SERVER_ITEM_SKIP_UPDATE;
        }
    }
    // Resume updates for every item.
    virtual void Slot13() {
        for (ItemTreeIterator it(tree); it.More(); it.Advance()) {
            it.Get()->flags &= ~SERVER_ITEM_SKIP_UPDATE;
        }
    }
    virtual inline LinkedItem *Slot19(ItemHeader *header);
    // No item by default.
    virtual LinkedItem *Slot20() { return 0; }
    virtual inline void Slot21(LinkedItem *item);
    // Record the server index. The original loads the whole word and
    // stores its low half.
    virtual int Slot22(LinkedItem *item, ItemHeader *header) {
        unsigned int index = unk1C;
        item->unk6 = index;
        return 1;
    }
    // Allow destruction.
    virtual int Slot23(LinkedItem *item) { return 1; }
    virtual inline int Slot24(LinkedItem *item);
    virtual inline int Slot25(LinkedItem *item);
    // Slot5 tries this before creating a new item.
    virtual LinkedItem *Slot26(ItemHeader *header) { return 0; }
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

// Slot23 of the script manager stores each link through a pointer to the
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

struct ServerItemListBase {
    ServerNodeHead head;            // 0x0

    // Advance before the pool overwrites the link.
    void Clear() {
        ServerItemListIterator it(&head);
        while (!it.Done()) {
            RenderLink *node = it.current;
            it.Advance();
            func_0013DB18(D_002C7910, node);
        }
        head.Reset();
    }

    // The padded shared tail in Slot22 of the script manager shows the assert.
    void PushFront(ServerItem *item) {
        ServerItemNode *node = static_cast<ServerItemNode *>(func_0013DA10(D_002C7910));
        node->next = 0;
        node->prev = 0;
        node->item = item;
        node->InsertAfter(&head);
        GAME_ASSERT();
    }

    ~ServerItemListBase() {
        Clear();
    }
};

// The server for a tree of items in one wad.
struct Class_002C2B38 : ItemServer {
    unsigned int references;        // 0x74
    unsigned int starts;            // 0x78
    ItemServerRecord *record;       // 0x7C
    ServerItemListBase list;        // 0x80
    wadContext *wad;                // 0x88

    // The group assigns the index when it links this server.
    Class_002C2B38(const ServerRecord *record) : ItemServer(record) {
        unk6 = 0xFFFF;
        id = record->tag;
        references = 1;
        starts = 0;
    }
    // Clear the list before passing the deletion flag to ItemServer.
    virtual ~Class_002C2B38() {}
    virtual void Slot3();
    virtual void Slot4();
    virtual ServerItem *Slot5(ItemHeader *header);
    virtual int Slot6(ServerItem *item);
    virtual int Slot8(ServerItem *item);
    virtual void Slot9(ServerItem *item);
};

// The script server uses the implicit destructor, inlining its base's.
struct Class_002BDAB0 : Class_002C2B38 {
    Pool *items;                    // 0x8C

    // The compiler also writes out a copy of this constructor that nothing
    // calls. config/units.toml drops it, as the original's linker did.
    Class_002BDAB0(const ServerRecord *record) : Class_002C2B38(record), items(0) {}
    virtual void Slot3();
    virtual ItemHeader *Slot10(const WadEntry *entry, const ItemHeader *data);
    // The root script has no entry point.
    virtual ItemHeader *Slot14(int) { return new ScriptRecord; }
    virtual LinkedItem *Slot19(ItemHeader *header);
    // Destroy the item in place before returning its storage.
    virtual void Slot21(LinkedItem *item) {
        static_cast<ServerItem4 *>(item)->~ServerItem4();
        func_0013DB18(items, item);
    }
    virtual int Slot24(LinkedItem *item);
    virtual int Slot25(LinkedItem *item);
};

extern "C" void func_00133450(Class_002BDAB0 *server);
extern "C" void func_001335F8(Class_002BDAB0 *server);
extern "C" wadContext *func_00132E38(ServerItem4 *item);

#endif
