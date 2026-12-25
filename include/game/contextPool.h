#ifndef GAME_CONTEXTPOOL_H
#define GAME_CONTEXTPOOL_H

#include "game/serverContext.h"

extern int D_0029BE00;

struct ContextNode : RenderLink {
    ServerContext *context;         // 0x8

    // Only the instruction order shows the assert.
    void Unlink() {
        GAME_ASSERT();
        prev->next = next;
        next->prev = prev;
        next = 0;
        prev = 0;
    }
};

struct ContextListBase {
    ServerNodeHead head;            // 0x0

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

    ServerContext *Pop() {
        ContextNode *node = static_cast<ContextNode *>(head.next);
        ServerContext *context = node->context;
        node->Unlink();
        func_0013DB18(D_002C7910, node);
        return context;
    }

    ~ContextListBase() {
        Clear();
    }
};

struct ContextEntry {
    int total;                      // 0x0
    int free;                       // 0x4
    int limit;                      // 0x8
    ContextListBase contexts;       // 0xC

    ContextEntry() : total(0), free(0), limit(D_0029BE00) {}

    ServerContext *Pop() {
        free--;
        return contexts.Pop();
    }
};

struct ContextMapNode {
    ContextEntry *value;            // 0x0
    ServerHeader *key;              // 0x4
    int level;                      // 0x8
    ContextMapNode *next[1];        // 0xC

    // The padded target at the end of the walk shows the assert.
    ContextMapNode *Next(int i) const {
        GAME_ASSERT();
        return next[i];
    }
};

struct ContextMap {
    int level;                      // 0x0
    unsigned int maxLevel;          // 0x4
    int initialised;                // 0x8
    ContextMapNode *header;         // 0xC
    ContextMapNode *finger;         // 0x10

    void func_00230B18();
    void func_00231E30(int maxLevel);
    ContextEntry *func_00232170(ServerHeader *const &key);
    void func_00232658(ServerHeader *const &key, ContextEntry *value);

    ContextEntry *Find(ServerHeader *key) {
        return func_00232170(key);
    }
    void Insert(ServerHeader *key, ContextEntry *value) {
        func_00232658(key, value);
    }

    void func_00131AC8();
    void func_00131AE8();
    ServerContext *func_00131C18(ServerHeader *header, int flag);
};

struct ContextMapIterator {
    ContextMapNode *node;           // 0x0
    int level;                      // 0x4

    ContextMapIterator(ContextMap *map) {
        level = 0;
        node = map->header ? map->header->Next(0) : 0;
    }
    bool Done() const {
        return !node;
    }
    ContextEntry *Get() const {
        return node->value;
    }
    void Advance() {
        node = node->Next(level);
    }
};

#endif
