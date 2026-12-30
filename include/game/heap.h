#ifndef GAME_HEAP_H
#define GAME_HEAP_H

#include "game/assert.h"

const unsigned int HEAP_MAGIC = 0xC0DE1111;
const unsigned int HEAP_DESTROYED = 0x1E73CFBC;
const unsigned int POOL_MAGIC = 0x31415927;
const unsigned int POOL_DESTROYED = 0xEFEC878A;
const unsigned int BLOCK_SIZE_MASK = 0x01FFFFFF;
const unsigned int BLOCK_PAD_SHIFT = 25;
const unsigned int BLOCK_PAD_MASK = 0x1F;
const unsigned int BLOCK_USED = 0x40000000;
const unsigned int BLOCK_USED_MASK = 0xC0000000;
const unsigned int HEAP_END_MARKER = BLOCK_USED | 1;
const unsigned int MIN_BLOCK_WORDS = 4;
const unsigned int ALLOCATION_ALIGNMENT = 8;
const unsigned int HEAP_STACK_CAPACITY = 128;

// Sizes include the header and its copy in the last word. Only free blocks
// have links. The heap's own header serves as the sentinel for the list.
struct HeapBlock {
    unsigned int header;           // 0x0
    HeapBlock *next;               // 0x4
    HeapBlock *prev;               // 0x8

    void Unlink() {
        HeapBlock *before = prev;
        HeapBlock *after = next;
        before->next = after;
        after->prev = before;
    }

    void SetSize(unsigned int words) {
        header = words;
        ((unsigned int *)this)[words - 1] = words;
    }

    // The word just before the payload repeats the tag even with padding. The
    // assert is a guess. func_0013DC78 is 8 bytes short without one, and of the
    // places tried this one leaves the fewest differences.
    void *Use(unsigned int words, unsigned int pad) {
        unsigned int value = words | BLOCK_USED | (pad << BLOCK_PAD_SHIFT);
        unsigned int *start = (unsigned int *)this;
        GAME_ASSERT();
        header = value;
        start[pad] = value;
        start[words - 1] = value;
        return start + (pad + 1);
    }
};

struct HeapEntry {
    HeapEntry *next;               // 0x0
};

struct Heap {
    HeapBlock freeList;            // 0x0
    Heap *next;                    // 0xC
    void *base;                    // 0x10
    unsigned int *lower;           // 0x14
    unsigned int *upper;           // 0x18
    HeapEntry *unk1C;              // 0x1C
    HeapEntry *unk20;              // 0x20
    unsigned int entryCount;       // 0x24
    char name[16];                 // 0x28
    HeapEntry unk38;               // 0x38
    HeapEntry unk3C[1];            // 0x3C  entryCount entries

    void Release(void *p);
};

struct PoolItem {
    PoolItem *next;                // 0x0
};

struct PoolChunk {
    PoolChunk *next;               // 0x0
};

struct Pool {
    unsigned int magic;            // 0x0
    Heap *heap;                    // 0x4
    unsigned int itemSize;         // 0x8
    unsigned short alignment;      // 0xC
    unsigned short grow;           // 0xE
    PoolItem *freeList;            // 0x10
    PoolChunk *chunks;             // 0x14

    // Only the instruction order shows this assert and the next one.
    void ChainInitialItems(int count, unsigned int itemSize) {
        GAME_ASSERT();
        PoolItem *item = freeList;
        for (int i = 0; i < count - 1; i++) {
            item->next = (PoolItem *)((unsigned int *)item + itemSize / sizeof(unsigned int));
            item = item->next;
        }
        item->next = 0;
    }

    void AddChunkItems(PoolChunk *chunk, unsigned int grow, unsigned int itemSize) {
        GAME_ASSERT();
        unsigned int pad = ((alignment - (unsigned int)(chunk + 1) % alignment) % alignment)
                         / sizeof(unsigned int);
        PoolItem *item = (PoolItem *)((unsigned int *)(chunk + 1) + pad);
        for (unsigned int i = 0; i < grow - 1; i++) {
            item->next = (PoolItem *)((unsigned int *)item + itemSize / sizeof(unsigned int));
            item = item->next;
        }
        item->next = freeList;
        freeList = (PoolItem *)((unsigned int *)(chunk + 1) + pad);
    }
};

extern Heap *D_0029BEB0;
extern Heap *D_0032F198;
extern Heap *D_00304728[HEAP_STACK_CAPACITY];

struct HeapStack {
    Heap **entries;                // 0x0
    unsigned int top;              // 0x4
    unsigned int capacity;         // 0x8

    // Only the instruction order shows the assert.
    void Init(Heap **storage, unsigned int count) {
        top = count;
        GAME_ASSERT();
        entries = storage;
        capacity = count;
    }

    bool Empty() const {
        return top == capacity;
    }

    Heap *Top() const {
        return !Empty() ? entries[top] : 0;
    }

    // Only the order in func_0013E180 shows the assert. The entry is loaded
    // before the new top is computed.
    void Pop() {
        GAME_ASSERT();
        top++;
    }

    // Only the order shows the assert. The top is loaded before the entries.
    Heap *Take() {
        GAME_ASSERT();
        Heap *heap = entries[top];
        Pop();
        return heap;
    }

    void Push(Heap *heap) {
        GAME_ASSERT();
        entries[--top] = heap;
    }

    void Replace(Heap *heap) {
        if (!heap && !Empty()) {
            Pop();
        } else {
            if (!Empty()) {
                Pop();
            }
            Push(heap);
        }
    }
};

extern HeapStack D_002CB940;

extern "C" void *__builtin_new(unsigned int size);
extern "C" void __builtin_delete(void *p);
extern "C" void *__builtin_vec_new(unsigned int size);
extern "C" void __builtin_vec_delete(void *p);
extern "C" void func_0013D6E0(void);
extern "C" Heap *func_0013D710(void *mem, unsigned int size, const char *name, unsigned int count);
extern "C" void func_0013D8A0(Heap *heap);
extern "C" Pool *func_0013D910(Heap *heap, unsigned int itemSize, int count, int grow, unsigned int align);
extern "C" void *func_0013DA10(Pool *pool);
extern "C" void func_0013DB18(Pool *pool, void *item);
extern "C" void func_0013DB28(Pool *pool);
extern "C" void func_0013DB98(void *p);
extern "C" void *func_0013DC78(Heap *heap, unsigned int size, unsigned int align);
extern "C" void *func_0013DE28(Heap *heap, unsigned int size, unsigned int align);
extern "C" Heap *func_0013E090(void);
extern "C" Heap *func_0013E0C0(Heap *heap);
extern "C" void func_0013E158(Heap *heap);
extern "C" Heap *func_0013E180(void);
extern "C" Heap *func_0013E1C0(void *p);
extern "C" unsigned int func_0013E1F8(Heap *heap, unsigned int align);

// Allocate on the current heap. Every caller computes the size before it asks
// for the heap, which shows an inline function.
inline void *AllocateAligned(unsigned int size, unsigned int align) {
    return func_0013DC78(func_0013E090(), size, align);
}

inline void *operator new(unsigned int size, Heap *heap, unsigned int align) {
    return func_0013DC78(heap, size, align);
}

#endif
