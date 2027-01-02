#ifndef GAME_PACKET_H
#define GAME_PACKET_H

#include "game/assert.h"
#include "game/heap.h"
#include "game/vector.h"

struct DmaChannel;

typedef unsigned long PacketHalf;
typedef Quadword PacketQuad;

const int DMA_CNT = 0x10000000;
const int DMA_NEXT = 0x20000000;
const int DMA_REF = 0x30000000;
const int DMA_RET = 0x60000000;
const int DMA_END = 0x70000000;
// CHCR.TTE sends the upper 64 bits of each DMA tag to VIF1.
const int DMA_TRANSFER_TAG = 0x40;
const int VIF_STCYCL = 0x01000000;
const int VIF_ITOP = 0x04000000;
const int VIF_STMOD = 0x05000000;
const int VIF_MSCAL = 0x14000000;
const int VIF_UNPACK_V4_32 = 0x6C000000;
const int VIF_DIRECT = 0x50000000;
const int VIF_NUM_SHIFT = 16;
const int VIF_NUM_MASK = 0xFF;
const int VIF_VL_SHIFT = 24;
const int VIF_VN_SHIFT = 26;
const int GS_REGISTER_COUNT = 99;
const int GS_FRAME_WIDTH_MASK = 0x3F;
// TEXA gives texels without their own alpha 0x80, and black ones 0.
const PacketHalf GS_TEXA_BLACK_TRANSPARENT = (PacketHalf)0x80 << 32 | 0x8080;

const int GIF_EOP_SHIFT = 15;
const int GIF_ADDRESS_DATA = 0xE;

// Words of a tag for packed vertices. Only the order in func_001421E0 shows that
// they have a type of their own. It stores the first vertex of the line before the
// line's tag, which the compiler does not do when both are plain integers.
enum GifTagWord {
    GIF_SET_PRIM = 1 << 14,
    GIF_ONE_REGISTER = 1 << 28,
    GIF_TWO_REGISTERS = 2 << 28,
    GIF_FOUR_REGISTERS = 4 << 28,
    GIF_XYZ2 = 5,
    GIF_XYZ2_TWICE = 0x55,
    GIF_UV_XYZ2_TWICE = 0x5353,
};

// GS registers, by address. func_0013EFF0 sends all but TEXFLUSH and FINISH.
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
    GS_TEXFLUSH = 63,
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
    GS_FINISH = 97,
};

// The register flush compares pending values with their cached copies.
struct PacketState {
    PacketHalf current[GS_REGISTER_COUNT];  // 0x0
    PacketHalf pending[GS_REGISTER_COUNT];  // 0x318
    PacketHalf masks[2];                   // 0x630

    bool Changed() const {
        return masks[0] + masks[1] != 0;
    }

    // Mark the cache unknown. The next flush then sends every register whose mask
    // bit is set, unless its pending value is all ones.
    void Invalidate() {
        for (unsigned int i = 0; i < GS_REGISTER_COUNT; i++) {
            current[i] = ~(PacketHalf)0;
        }
    }

    void Reset() {
        Invalidate();
        masks[0] = masks[1] = 0;
    }
};

const unsigned int PACKET_ALIGNMENT = 64;
const unsigned int CONTEXT_OWNS_BUFFER = 2;

inline unsigned int RoundPacketSize(unsigned int size) {
    return size & ~(PACKET_ALIGNMENT - 1);
}

// A packet under construction and the GS registers set in it.
struct Class_002BFD30 {
    unsigned int *start;           // 0x0
    unsigned int *write;           // 0x4
    unsigned int *end;             // 0x8
    unsigned int *buffer;          // 0xC
    unsigned int flags;            // 0x10
    PacketState state;             // 0x18

    Class_002BFD30(unsigned int size) {
        flags = 0;
        state.Reset();
        start = write = buffer = (unsigned int *)AllocateAligned(RoundPacketSize(size),
                                                                 PACKET_ALIGNMENT);
        end = start + size / sizeof(*buffer);
        SetFlags(CONTEXT_OWNS_BUFFER);
    }

    virtual ~Class_002BFD30() {
        if (flags & CONTEXT_OWNS_BUFFER) {
            func_0013DB98(buffer);
        }
    }
    virtual void SwapBuffers() {}

    bool Empty() const {
        return start == write;
    }

    // Every caller calls it, so its body comes after them (src/game/packetContext.cpp).
    void SetFlags(unsigned int bits);
};

// A context with two halves. One is filled at a time.
struct Class_002BFD10 : Class_002BFD30 {
    unsigned int halfSize;         // 0x660  in words
    int firstHalf;                 // 0x664  1 while the first half is filled
    unsigned int used;             // 0x668  words, at the last swap
    unsigned int mostUsed;         // 0x66C

    Class_002BFD10(unsigned int size) : Class_002BFD30(RoundPacketSize(size) * 2) {
        // Slot 2 of Class_002BB348 shows that the counts are cleared before the
        // pointers are set.
        used = mostUsed = 0;
        halfSize = RoundPacketSize(size) / sizeof(*buffer);
        start = write = buffer;
        end = buffer + halfSize;
        firstHalf = 1;
    }

    virtual void SwapBuffers();
};

inline unsigned int *OtherHalfStart(const Class_002BFD10 *context) {
    return context->firstHalf ? context->buffer + context->halfSize : context->buffer;
}

// A double-buffered context that also counts the part of a half outside start to
// end: data placed before the packet and data allocated down from the end.
// Its destructor and SwapBuffers call those of Class_002BFD10, which shows the
// base. func_0013FCA8 has no store of that class's table, because the inlined
// constructors overwrite it with no call in between.
struct Class_002BFCF0 : Class_002BFD10 {
    int reservedQuadwords;         // 0x670  at the last swap
    int mostReservedQuadwords;     // 0x674

    Class_002BFCF0(unsigned int size) : Class_002BFD10(size) {
        ResetCounts();
    }

    virtual void SwapBuffers() {
        // The half that is not in use, as in the original. Its address cancels out.
        unsigned int *half = OtherHalfStart(this);
        reservedQuadwords = ((start - half) + (half + halfSize - end)) >> 2;
        if (reservedQuadwords > mostReservedQuadwords) {
            mostReservedQuadwords = reservedQuadwords;
        }
        Class_002BFD10::SwapBuffers();
    }

    // Like SetFlags, its body comes after its caller.
    void ResetCounts();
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

// func_0013FE10 leaves an entry with this flag out of the chain of packets.
const int RENDER_UNCHAINED = 4;

struct RenderEntry {
    Class_002BFD30 *context;       // 0x0
    unsigned int key;              // 0x4
    RenderCallback callback;       // 0x8
    int flags;                     // 0xC

    RenderEntry(Class_002BFD30 *context, unsigned int key, RenderCallback callback, int flags)
        : context(context), key(key), callback(callback), flags(flags) {}

    // func_001401A0 skips an entry with this flag, func_0013FE10 only when it
    // chains the packets. Its meaning is unknown.
    bool Flag2() const {
        return flags & 2;
    }
};

// The circular list head has only the links. Only nodes carry an entry.
struct RenderLink {
    RenderLink *next;              // 0x0
    RenderLink *prev;              // 0x4

    RenderLink *Next() const {
        return next;
    }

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

const int GS_FINISH_PENDING = 1;
const int GS_FINISH_DONE = 2;

// How func_001429E8 draws the last displayed image: red, green, blue, the share of
// the new picture (0x80 is all of it) and the margin to leave out, in 1/16 pixel.
// func_00142E00 sets all five.
extern unsigned int D_0029BFCC;
extern unsigned int D_0029BFD0;
extern unsigned int D_0029BFD4;
extern unsigned int D_0029BFD8;
extern int D_0029BFDC;

// An effect that runs through three segments, from each color and margin to the next.
// x, y, z and w of a color are red, green, blue and the share of the new picture.
struct DisplayEffect {
    Vector colors[4];              // 0x0
    float durations[3];            // 0x40
    int margins[4];                // 0x4C
    int unk5C;                     // 0x5C
};

extern DisplayEffect D_002CBC00;    // the last effect started
extern float D_0029BFC8;           // elapsed time, negative skips the effect step
extern int D_0029BFE0;             // which copy func_00143008 builds, nothing found sets 3
extern float D_0029BFE4;           // time left before the copy switches back
extern short D_0029BFE8;           // the copy to use without an effect, 0 or 1
extern int D_0029BFEC;             // the flip packet must be rebuilt

extern int D_0029C7CC;
// On FINISH the GS interrupt handler func_00182DD8 sets this to GS_FINISH_DONE.
// vid::WaitForDMAComplete and slot 3 of Class_002BD7C8 poll it while it is GS_FINISH_PENDING.
extern volatile int D_0029C7D0;
extern NodePool D_002C7910;
extern PacketStateStack D_002CBB98;
extern RenderLink D_002CBBB0;
extern Class_002BFD30 *D_0032ED5C;
extern unsigned int D_0032ED60;
extern Class_002BFD30 *D_0032ED68[CONTEXT_STACK_CAPACITY];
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
extern Class_002BFD30 *D_0033103C;  // the packet of func_00140660
extern Class_002BFD30 *D_00331040;  // the packet of func_00140918
extern Class_002BFD30 *D_00331044;  // the packets sent around a flip

// Step to the next entry, or return false at the list's head. The search in
// func_0013FE10 suggests an inline function. It has the step and the end test at
// the bottom. With both written in the loop, the compiler puts them at the top.
inline bool NextRenderLink(RenderLink *&pos) {
    pos = pos->next;
    if (pos == &D_002CBBB0) {
        return false;
    }
    return true;
}

// Packed GIF tag with one register per loop.
inline void WriteGifTag(int eop, unsigned int reg, unsigned int count) {
    unsigned int *tag = D_0032F168;
    tag[0] = count | (eop << GIF_EOP_SHIFT);
    tag[1] = GIF_ONE_REGISTER;
    tag[2] = reg;
    tag[3] = 0;
    D_0032F168 += 4;
}

inline unsigned int *AlignPacket(unsigned int *p) {
    while ((unsigned int)p & (sizeof(PacketQuad) - 1)) {
        *p++ = 0;
    }
    return p;
}

// The order in func_0013FE10 shows the assert. Both tag words and the new
// write pointer are stored before the pop starts aligning it. Without the
// assert func_0023E7A8 does not match either.
inline void WriteDmaTag(unsigned int code, unsigned int address) {
    unsigned int *p = AlignPacket(D_0032F168);
    *p++ = code;
    *p++ = address;
    D_0032F168 = p;
    GAME_ASSERT();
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
extern "C" void func_0013F8C8(Class_002BFD30 *context);
extern "C" void func_0013F8E8(unsigned int address, int count, int vuAddress, int offset);
extern "C" void func_0013F970(unsigned int address, unsigned int code, unsigned int flags);
extern "C" void func_0013F9C8(void);
extern "C" void func_0013FA20(void);
extern "C" void func_0013FA48(void);
extern "C" unsigned int func_0013FA78(void);
extern "C" void func_0013FAB8(RenderEntry *entry);
extern "C" Class_002BFD30 *func_0013FB48(unsigned int size, unsigned int key, RenderCallback callback, int flags);
extern "C" Class_002BFD30 *func_0013FCA8(unsigned int size, unsigned int key, RenderCallback callback, int flags);
extern "C" void func_0013FE10(void);
extern "C" void func_001401A0(void);
extern "C" void func_001403C8(void);
extern "C" void func_00140578(void);
extern "C" void func_00140660(void);
extern "C" void func_00140878(void);
extern "C" void func_00140918(void);
extern "C" void func_00140948(void);
extern "C" void func_001421E0(void);
extern "C" void func_001426C0(int blend);
extern "C" void func_001429E8(int plainCopy);
extern "C" void func_00142DA0(const DisplayEffect *effect);
extern "C" void func_00142E00(void);
extern "C" void func_00143008(void);
extern "C" void func_001431F8(void);
extern "C" void func_00143620(void);

// Contexts grow down from capacity. The parallel state stack grows up from -1.
inline bool PacketStackEmpty() {
    return D_0032ED60 >= CONTEXT_STACK_CAPACITY;
}

inline Class_002BFD30 *TopPacketContext() {
    GAME_ASSERT();
    return D_0032ED68[D_0032ED60];
}

// The padded labels after saving the old top in func_0013FE10 show the assert.
// func_001401A0 matches without it too.
inline void PushPacketContext(Class_002BFD30 *context) {
    GAME_ASSERT();
    if (!PacketStackEmpty()) {
        D_0032ED68[D_0032ED60]->write = D_0032F168;
    }
    D_0032ED68[--D_0032ED60] = context;
    func_0013F8C8(context);
    D_002CBB98.Push(&context->state);
}

// Only the instruction order in the three kicks shows the assert. In
// func_00140948 both arguments of func_0013F730 are ready before the store
// of GS_FINISH_PENDING. Without the assert the second moves into the delay slot.
inline void PopPacketContext() {
    GAME_ASSERT();
    D_0032F168 = AlignPacket(D_0032F168);
    Class_002BFD30 *old = D_0032ED68[D_0032ED60];
    D_0032ED60++;
    old->write = D_0032F168;
    if (D_0032ED60 < CONTEXT_STACK_CAPACITY) {
        func_0013F8C8(D_0032ED68[D_0032ED60]);
    }
    D_002CBB98.Pop();
}

// Empty the current context and mark its registers unknown. The masks stay.
inline void RestartPacketContext() {
    Class_002BFD30 *context = TopPacketContext();
    context->write = context->start;
    context->state.Invalidate();
    func_0013F8C8(TopPacketContext());
}

// A virtual call can change the current context. Read the top again afterward.
inline void SwapPacketBuffers() {
    TopPacketContext()->SwapBuffers();
    func_0013F8C8(TopPacketContext());
}

#endif
