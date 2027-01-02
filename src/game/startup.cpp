#include "game/iop.h"
#include "game/startup.h"
#include "game/listPool.h"
#include "game/serverTable.h"
#include "game/snd.h"
#include "game/sys.h"
#include "game/unknown.h"
#include "game/vu0Upload.h"

const unsigned int TIMER0_MODE = 0x10000010;
const unsigned int TIMER1_MODE = 0x10000810;

// Addresses with this bit reach memory past the data cache.
const unsigned int UNCACHED = 0x20000000;
const unsigned int IOP_BUFFER_ALIGNMENT = 0x40;

const int SMPD_SETUP = 1;

const unsigned int ROOT_HEAP_ENTRIES = 0x40;
const unsigned int STACK_GUARD_MAGIC = 0x0BADC0DE;

// Start timers 0 and 1. Only the instruction order shows the assert.
Timers::Timers() {
    GAME_ASSERT();
    *(volatile unsigned int *)TIMER0_MODE = 0x82;
    *(volatile unsigned int *)TIMER1_MODE = 0x83;
    D_0029BE14 = 1;
    D_00303628 = 0;
    D_00303630 = 0;
    lastTimer0 = 0;
    lastTimer1 = 0;
}

// Round the size up to whole cache lines. Both calls keep a check for a zero
// divisor from it.
static inline void *AllocateIopBuffer(unsigned int size, unsigned int align) {
    return AllocateAligned((size + align - 1) / align * align, align);
}

// Set up the sound library and give the game's sound module its buffers. Returns
// what the module's setup call returns.
extern "C" int func_001389D8(void) {
    func_0026B6D0(0);
    D_0029BE4C = (char *)AllocateIopBuffer(0x40, IOP_BUFFER_ALIGNMENT);
    D_0029BE50 = (IopStatus *)AllocateIopBuffer(sizeof(IopStatus), IOP_BUFFER_ALIGNMENT);
    switch (func_0017AA78()) {
    case 0:
        D_003053D0.device = 0x40000000;
        break;
    case 1:
        D_003053D0.device = 0x80000000;
        break;
    case -2:
    case -1:
    case 2:
        break;
    }
    D_003053D0.buffer = D_0029BE4C;
    D_003053D0.unk8 = 0x20;
    D_003053D0.status = D_0029BE50;
    D_003053D0.statusSize = sizeof(IopStatus);
    int result = func_0026CA18(SMPD, SMPD_SETUP, sizeof(D_003053D0), &D_003053D0);
    D_0029BE4C = (char *)((unsigned int)D_0029BE4C | UNCACHED);
    D_0029BE50 = (IopStatus *)((unsigned int)D_0029BE50 | UNCACHED);
    return result;
}

// Make the pools of list nodes and skip list nodes.
extern "C" void func_00138B10(void) {
    D_002C7910.Init(12, 0x1000);
    func_00178D38(0x80, 0x80);
    D_002C7920.Init(12, 0x1000);
    D_002C7930.Init(7, 0x100);
    D_0030463C = D_0029C4DC;
    D_00304640 = D_0029C4E0;
}

// Make the root heap from the end of the program to the stack and mark the
// last word below the stack. Only the instruction order shows the asserts.
extern "C" void func_00138CB0(void) {
    func_0013D6E0();
    GAME_ASSERT();
    D_0030471C = ((unsigned int)D_0035C1A8 + (unsigned int)D_00000000 + 15) & 0xFFFFFFF0;
    GAME_ASSERT();
    D_00304720 = (unsigned int)&D_01FF8000[-1];
    func_0013D710((void *)D_0030471C, D_00304720 - D_0030471C, "Root", ROOT_HEAP_ENTRIES);
    D_0032F198 = func_0013E090();
    D_01FF8000[-1].magic = STACK_GUARD_MAGIC;
}

// Keep the arguments, start each part of the game and run its main loop.
int main(int argc, char **argv) {
    D_0032F3F8 = argc;
    D_0032F3FC = argv;
    func_0017AA88(argc, argv, D_00304724);
    func_0017ACB8();
    func_00138B10();
    func_001838D0();
    func_0017A910();
    func_0021FF60();
    func_0017BC80();
    sys::Boot2();
    func_0017AA18();
    func_0017A9B0();
    return 0;
}
