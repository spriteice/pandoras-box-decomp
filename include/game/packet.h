#ifndef GAME_PACKET_H
#define GAME_PACKET_H

#include "game/assert.h"
#include "game/heap.h"
#include "game/vector.h"

struct DmaChannel;

typedef unsigned long PacketHalf;
typedef Quadword PacketQuad;

const int DMA_CNT = 0x10000000;
const int DMA_REF = 0x30000000;
const int DMA_END = 0x70000000;
// CHCR.TTE sends the upper 64 bits of each DMA tag to VIF1.
const int DMA_TRANSFER_TAG = 0x40;
const int VIF_ITOP = 0x04000000;
const int VIF_UNPACK_V4_32 = 0x6C000000;
const int VIF_DIRECT = 0x50000000;
const int VIF_NUM_SHIFT = 16;
const int VIF_NUM_MASK = 0xFF;
const int VIF_VL_SHIFT = 24;
const int VIF_VN_SHIFT = 26;
const int GS_REGISTER_COUNT = 99;

const int GIF_EOP_SHIFT = 15;
const int GIF_ONE_REGISTER = 0x10000000;
const int GIF_ADDRESS_DATA = 0xE;

// GS registers sent by func_0013EFF0, by address.
enum GsRegister {
    GS_RGBAQ = 1,
    GS_TEX0_1 = 6,
    GS_TEX0_2 = 7,
    GS_CLAMP_1 = 8,
    GS_CLAMP_2 = 9,
    GS_TEX1_1 = 20,
    GS_TEX1_2 = 21,
    GS_XYOFFSET_1 = 24,
    GS_XYOFFSET_2 = 25,
    GS_PRMODECONT = 26,
    GS_TEXA = 59,
    GS_SCISSOR_1 = 64,
    GS_SCISSOR_2 = 65,
    GS_ALPHA_1 = 66,
    GS_ALPHA_2 = 67,
    GS_DIMX = 68,
    GS_DTHE = 69,
    GS_COLCLAMP = 70,
    GS_TEST_1 = 71,
    GS_TEST_2 = 72,
    GS_FRAME_1 = 76,
    GS_FRAME_2 = 77,
    GS_ZBUF_1 = 78,
    GS_ZBUF_2 = 79,
};

// The register flush compares pending values with their cached copies.
struct PacketState {
    PacketHalf current[GS_REGISTER_COUNT];  // 0x0
    PacketHalf pending[GS_REGISTER_COUNT];  // 0x318
    PacketHalf masks[2];                   // 0x630

    bool Changed() const {
        return masks[0] + masks[1] != 0;
    }
};

struct PacketContext {
    unsigned int *start;           // 0x0
    unsigned int *write;           // 0x4
    unsigned int *end;             // 0x8
    unsigned int *buffer;          // 0xC
    unsigned int flags;            // 0x10
    PacketState state;             // 0x18

    // The original destructor is inline. Leave both virtuals undefined
    // while the vtable still belongs to assembly.
    virtual ~PacketContext();
    virtual void SwapBuffers();
};

const unsigned int CONTEXT_STACK_CAPACITY = 256;
const int STATE_STACK_CAPACITY = 4;

struct PacketStateStack {
    PacketState *entries[STATE_STACK_CAPACITY];  // 0x0
    int top;                                   // 0x10

    // Only the order in func_0013F4E0 shows the assert. It copies eop
    // before finishing the address of the stack.
    PacketState *Top() const {
        GAME_ASSERT();
        return entries[top];
    }

    // The push assert keeps this code apart from the test that follows the
    // push. The pop assert aligns the test at the end of the walk.
    void Push(PacketState *state) {
        GAME_ASSERT();
        entries[++top] = state;
    }

    void Pop() {
        GAME_ASSERT();
        top--;
    }
};

typedef void (*RenderCallback)(void);

struct RenderEntry {
    PacketContext *context;        // 0x0
    unsigned int key;              // 0x4
    RenderCallback callback;       // 0x8
    int flags;                     // 0xC

    // func_001401A0 skips an entry with this flag. Its meaning is unknown.
    bool Flag2() const {
        return flags & 2;
    }
};

// The circular list head has only the links. Only nodes carry an entry.
struct RenderLink {
    RenderLink *next;              // 0x0
    RenderLink *prev;              // 0x4

    // Only the order in SoundEmitter::Play and in Slot19 of the emitter servers'
    // manager shows the assert. The old tail is read before the arguments of the
    // next call or the list's address are copied.
    void InsertBefore(RenderLink *pos) {
        RenderLink *before = pos->prev;
        GAME_ASSERT();
        pos->prev = this;
        prev = before;
        next = pos;
        before->next = this;
    }

    // Only the order shows the assert, for example in SoundEmitter::RemoveSounds
    // and in ContextMap::func_00131AE8.
    void Unlink() {
        GAME_ASSERT();
        prev->next = next;
        next->prev = prev;
        next = 0;
        prev = 0;
    }
};

struct RenderNode : RenderLink {
    RenderEntry *entry;            // 0x8

    // Only the order of the three stores shows the assert.
    void Init(RenderEntry *value) {
        next = 0;
        prev = 0;
        GAME_ASSERT();
        entry = value;
    }
};

// The pool of 12-byte list nodes. Only the instruction order in func_00138B10
// shows the assert and that the pointer is a member.
struct NodePool {
    Pool *pool;                     // 0x0

    void Init(unsigned int size, unsigned int count) {
        GAME_ASSERT();
        pool = func_0013D910(func_0013E090(), size, count, 0, 8);
    }
};

extern int D_0029C7CC;
extern NodePool D_002C7910;
extern PacketStateStack D_002CBB98;
extern RenderLink D_002CBBB0;
extern PacketContext *D_0032ED5C;
extern unsigned int D_0032ED60;
extern PacketContext *D_0032ED68[CONTEXT_STACK_CAPACITY];
extern unsigned int *D_0032F168;
extern unsigned int D_00331010;
extern unsigned int D_00331014;
extern unsigned int *D_00331018;
extern unsigned int *D_0033101C;
extern DmaChannel *D_00331020;
extern DmaChannel *D_00331024;
extern DmaChannel *D_00331028;
extern DmaChannel *D_0033102C;
extern unsigned int D_00331030;
extern unsigned int D_00331034;
extern unsigned int D_00331038;

inline unsigned int *AlignPacket(unsigned int *p) {
    while ((unsigned int)p & (sizeof(PacketQuad) - 1)) {
        *p++ = 0;
    }
    return p;
}

inline PacketQuad PackTag(PacketHalf dma, PacketHalf vif) {
    PacketQuad tag;
    asm("pcpyld %0, %1, %2" : "=r"(tag) : "r"(vif), "r"(dma));
    return tag;
}

extern "C" void func_0013EFF0(PacketState *state, int eop);
extern "C" void func_0013F4E0(int eop);
extern "C" void func_0013F540(unsigned int code);
extern "C" void func_0013F590(unsigned int code, unsigned int address);
extern "C" unsigned int func_0013F5E0(void);
extern "C" unsigned int func_0013F648(void);
extern "C" void func_0013F6B8(void);
extern "C" void func_0013F730(int channel, int interrupt);
extern "C" void func_0013F8A0(void);
extern "C" void func_0013F8C8(PacketContext *context);
extern "C" void func_0013F8E8(unsigned int address, int count, int vuAddress, int offset);
extern "C" void func_0013F970(unsigned int address, unsigned int code, unsigned int flags);
extern "C" void func_0013F9C8(void);
extern "C" void func_0013FA20(void);
extern "C" void func_0013FA48(void);
extern "C" unsigned int func_0013FA78(void);
extern "C" void func_0013FAB8(RenderEntry *entry);
extern "C" void func_001401A0(void);

// Contexts grow down from capacity. The parallel state stack grows up from -1.
inline bool PacketStackEmpty() {
    return D_0032ED60 >= CONTEXT_STACK_CAPACITY;
}

inline PacketContext *TopPacketContext() {
    GAME_ASSERT();
    return D_0032ED68[D_0032ED60];
}

// In func_0013FE10, still in assembly, the padded labels after saving the old
// top suggest the assert before the test. func_001401A0 matches without it.
inline void PushPacketContext(PacketContext *context) {
    GAME_ASSERT();
    if (!PacketStackEmpty()) {
        D_0032ED68[D_0032ED60]->write = D_0032F168;
    }
    D_0032ED68[--D_0032ED60] = context;
    func_0013F8C8(context);
    D_002CBB98.Push(&context->state);
}

inline void PopPacketContext() {
    D_0032F168 = AlignPacket(D_0032F168);
    PacketContext *old = D_0032ED68[D_0032ED60];
    D_0032ED60++;
    old->write = D_0032F168;
    if (D_0032ED60 < CONTEXT_STACK_CAPACITY) {
        func_0013F8C8(D_0032ED68[D_0032ED60]);
    }
    D_002CBB98.Pop();
}

// A virtual call can change the current context. Read the top again afterward.
inline void SwapPacketBuffers() {
    TopPacketContext()->SwapBuffers();
    func_0013F8C8(TopPacketContext());
}

#endif
