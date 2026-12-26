#include "game/heap.h"
#include "game/libc.h"

// Allocate on the current heap.
extern "C" void *__builtin_new(unsigned int size) {
    return AllocateAligned(size, ALLOCATION_ALIGNMENT);
}

// Free a non-null allocation.
extern "C" void __builtin_delete(void *p) {
    if (p) {
        func_0013DB98(p);
    }
}

// Allocate an array in the same way.
extern "C" void *__builtin_vec_new(unsigned int size) {
    return AllocateAligned(size, ALLOCATION_ALIGNMENT);
}

// Free a non-null array.
extern "C" void __builtin_vec_delete(void *p) {
    if (p) {
        func_0013DB98(p);
    }
}

// Set up the current-heap stack: empty, and growing down from its end.
extern "C" void func_0013D6E0(void) {
    D_002CB940.Init(D_00304728, HEAP_STACK_CAPACITY);
}

#ifdef NONMATCHING
// Create a heap in the supplied memory and make it current. The compiler
// stores the last entry's null later than the original and the upper end marker
// earlier. It uses other registers for the heap list's address, the first
// entry's address, the loop's counter and limit, the marker's value and the
// address of the heap stack. Only the instruction order shows the assert.
extern "C" Heap *func_0013D710(void *mem, unsigned int size, const char *name, unsigned int count) {
    GAME_ASSERT();
    Heap *heap = (Heap *)mem;
    heap->freeList.header = HEAP_MAGIC;
    if (name) {
        func_00289D38(heap->name, name, sizeof(heap->name) - 1);
        heap->name[sizeof(heap->name) - 1] = 0;
    } else {
        heap->name[0] = 0;
    }

    heap->unk1C = &heap->unk38;
    heap->next = D_0029BEB0;
    D_0029BEB0 = heap;
    heap->upper = (unsigned int *)((char *)mem + size) - 1;
    heap->base = heap;
    heap->entryCount = count;
    heap->unk38.next = 0;
    HeapEntry *entries = heap->unk3C;
    heap->unk20 = entries;
    unsigned int i;
    for (i = 0; i < count - 1; i++) {
        entries[i].next = &entries[i + 1];
    }

    unsigned int *lower = (unsigned int *)(heap->unk20 + count);
    entries[i].next = 0;
    unsigned int *upper = heap->upper;
    *lower = HEAP_END_MARKER;
    heap->lower = lower++;
    *upper = HEAP_END_MARKER;

    HeapBlock *block = (HeapBlock *)lower;
    heap->freeList.next = block;
    heap->freeList.prev = block;
    block->SetSize(upper - (unsigned int *)block);
    block->prev = block->next = &heap->freeList;
    D_002CB940.Replace(heap);
    return heap;
}
#endif

// Check the first link before testing for an empty list. The assert on
// falling out of the loop aligns the common return.
extern "C" void func_0013D8A0(Heap *heap) {
    if (func_0013E090() == heap) {
        func_0013E0C0(heap->next);
    }
    Heap **link = &D_0029BEB0;
    Heap *current = *link;
    do {
        if (current == heap) {
            *link = current->next;
            current->freeList.header = HEAP_DESTROYED;
            return;
        }
        link = &current->next;
        current = *link;
    } while (current);
    GAME_ASSERT();
}

// Allocate a pool and chain the initial items. Even a pool with no initial
// items computes alignment, and the allocation is assumed to succeed. Only
// the order of the register saves shows the first assert.
extern "C" Pool *func_0013D910(Heap *heap, unsigned int itemSize, int count, int grow, unsigned int align) {
    GAME_ASSERT();
    unsigned int bytes = count * itemSize;
    unsigned int overhead = sizeof(Pool) + align - sizeof(unsigned int);
    Pool *pool = (Pool *)func_0013DC78(heap, bytes + overhead, ALLOCATION_ALIGNMENT);
    GAME_ASSERT();
    unsigned int offset = (unsigned int)(pool + 1) % align;
    unsigned int pad = (align - offset) % align;
    pool->magic = POOL_MAGIC;
    pool->heap = heap;
    pool->alignment = align;
    pool->grow = grow;
    pool->itemSize = itemSize;
    pool->chunks = 0;
    if (!count) {
        pool->freeList = 0;
    } else {
        pool->freeList = (PoolItem *)((char *)(pool + 1) + pad);
        pool->ChainInitialItems(count, itemSize);
    }
    return pool;
}

// Grow an empty pool if possible and take its first item. The assert
// after advancing the list aligns the common return.
extern "C" void *func_0013DA10(Pool *pool) {
    if (!pool->freeList) {
        unsigned int grow = pool->grow;
        if (grow) {
            unsigned int itemSize = pool->itemSize;
            PoolChunk *chunk = (PoolChunk *)func_0013DC78(
                pool->heap, itemSize * grow + pool->alignment, ALLOCATION_ALIGNMENT);
            if (!chunk) {
                return 0;
            }
            PoolChunk *old = pool->chunks;
            pool->chunks = chunk;
            chunk->next = old;
            pool->AddChunkItems(chunk, grow, itemSize);
        } else {
            return 0;
        }
    }
    PoolItem *item = pool->freeList;
    pool->freeList = item->next;
    GAME_ASSERT();
    return item;
}

// Return an item to the front of the pool's free list.
extern "C" void func_0013DB18(Pool *pool, void *item) {
    PoolItem *old = pool->freeList;
    pool->freeList = (PoolItem *)item;
    ((PoolItem *)item)->next = old;
}

// Destroy a pool: free the chunks it grew by, then the pool with its initial items.
extern "C" void func_0013DB28(Pool *pool) {
    PoolChunk *chunk = pool->chunks;
    while (chunk) {
        PoolChunk *next = chunk->next;
        func_0013DB98(chunk);
        chunk = next;
    }
    pool->magic = POOL_DESTROYED;
    func_0013DB98(pool);
}

// Merge free neighbours before inserting the block at the head of the list.
// Only the instruction order shows the first assert.
inline void Heap::Release(void *p) {
    GAME_ASSERT();
    unsigned int *start = (unsigned int *)p - 1;
    unsigned int header = *start;
    start -= (header >> BLOCK_PAD_SHIFT) & BLOCK_PAD_MASK;
    unsigned int words = header & BLOCK_SIZE_MASK;
    GAME_ASSERT();

    unsigned int below = start[-1];
    unsigned int size = below & BLOCK_SIZE_MASK;
    HeapBlock *above = (HeapBlock *)(start + words);
    if (!(below & BLOCK_USED_MASK)) {
        HeapBlock *prev = (HeapBlock *)(start - size);
        prev->Unlink();
        words += size;
        start = (unsigned int *)prev;
    }

    unsigned int nextSize = above->header & BLOCK_SIZE_MASK;
    if (!(above->header & BLOCK_USED_MASK)) {
        above->Unlink();
        words += nextSize;
    }

    HeapBlock *block = (HeapBlock *)start;
    HeapBlock *first = freeList.next;
    block->prev = &freeList;
    block->next = first;
    first->prev = block;
    block->SetSize(words);
    freeList.next = block;
}

// Free through the owning heap, with no null check.
extern "C" void func_0013DB98(void *p) {
    Heap *heap = func_0013E1C0(p);
    heap->Release(p);
}

#ifdef NONMATCHING
// Take the first block that fits, splitting off any usable remainder.
// The compiler uses different registers and instruction order for the
// free-list links and boundary words in both allocation cases, and another
// register for the available size. It builds the result in the return register,
// where the original copies it at the end. The first assert is a guess from the
// order of the register saves.
extern "C" void *func_0013DC78(Heap *heap, unsigned int size, unsigned int align) {
    GAME_ASSERT();
    if (size < sizeof(unsigned int) && strcmp(heap->name, "Debug") == 0) {
        // Only the string comparison remains of this debug check.
    }
    // One word at each end, with room for both links when freed.
    unsigned int words = (size + 3) / 4 + 2;
    if (words < MIN_BLOCK_WORDS) {
        words = MIN_BLOCK_WORDS;
    }

    for (HeapBlock *block = heap->freeList.next; block != &heap->freeList; block = block->next) {
        unsigned int available = block->header & BLOCK_SIZE_MASK;
        if (available < words) {
            continue;
        }

        unsigned int pad = 0;
        if (align > sizeof(unsigned int)) {
            pad = (unsigned int)&block->next % align;
            if (pad) {
                pad = (align - pad) / 4;
            }
            GAME_ASSERT();
        }
        unsigned int used = words + pad;
        if (available < used) {
            continue;
        }

        void *result;
        if (available - used >= MIN_BLOCK_WORDS) {
            HeapBlock *rest = (HeapBlock *)((unsigned int *)block + used);
            HeapBlock *next = block->next;
            HeapBlock *prev = block->prev;
            prev->next = rest;
            next->prev = rest;
            rest->prev = prev;
            rest->next = next;
            unsigned int remaining = (unsigned int *)block + available - (unsigned int *)rest;
            result = block->Use(used, pad);
            rest->SetSize(remaining);
        } else {
            block->Unlink();
            result = block->Use(available, pad);
        }
        return result;
    }
    return 0;
}
#endif

// Read the current heap, or null on an empty stack.
extern "C" Heap *func_0013E090(void) {
    return D_002CB940.Top();
}

// Return the old top. A null replacement pops, or is pushed if the stack is
// empty. A padded label shows the assert, and copying the argument first
// places it at the start.
extern "C" Heap *func_0013E0C0(Heap *heap) {
    GAME_ASSERT();
    Heap *old = D_002CB940.Top();
    D_002CB940.Replace(heap);
    return old;
}

// Make this heap current until the matching pop.
extern "C" void func_0013E158(Heap *heap) {
    D_002CB940.Push(heap);
}

// Restore the previous heap and return the one removed.
extern "C" Heap *func_0013E180(void) {
    return D_002CB940.Take();
}

// Find the first heap whose inclusive bounds contain the address.
extern "C" Heap *func_0013E1C0(void *p) {
    Heap *heap = D_0029BEB0;
    while (heap && (p < heap->base || p > heap->upper)) {
        heap = heap->next;
    }
    return heap;
}

// The largest payload in bytes that one free block can hold at the given alignment. Without a
// heap it takes the current one. An empty stack gives null, which is then read. The size
// must be masked and the two tag words taken off in separate statements to match.
extern "C" unsigned int func_0013E1F8(Heap *heap, unsigned int align) {
    if (!heap) {
        // Pads the case of an empty stack at 0013E230.
        GAME_ASSERT();
        heap = D_002CB940.Top();
    }
    // Pads the join before the walk at 0013E240.
    GAME_ASSERT();
    unsigned int best = 0;
    for (HeapBlock *block = heap->freeList.next; block != &heap->freeList; block = block->next) {
        unsigned int room = block->header & BLOCK_SIZE_MASK;
        room -= 2;
        if (align > sizeof(unsigned int)) {
            unsigned int pad = (unsigned int)&block->next % align;
            if (pad) {
                pad = (align - pad) / 4;
            }
            if (pad < room) {
                room -= pad;
            } else {
                room = 0;
            }
        }
        if (room > best) {
            best = room;
        }
    }
    return best * sizeof(unsigned int);
}
