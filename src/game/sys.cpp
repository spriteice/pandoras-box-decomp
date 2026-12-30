#include "game/libkernl.h"
#include "game/serverTable.h"
#include "game/setting.h"
#include "game/snd.h"
#include "game/stdDynaStringDB.h"
#include "game/sys.h"
#include "game/timeStep.h"
#include "game/unknown.h"

// sys: boot. sys::Boot2 runs the subsystem initialisers in order and installs
// a DMA handler on channel 8. Matches with ee-gcc 2.95.3-136 -Os -G0
// -fno-exceptions.
void sys::Boot2() {
    func_00175978();
    func_00175CD0();
    func_0017E530();
    func_0017BFF0();
    func_00131A58();
    func_00118798();
    AddDmacHandler(8, handler_00157358, 0);
    func_00182810();
    func_0021C788();
    func_0017D778();
}

extern "C" void func_0017A9B0(void) {
    func_0021FEF0();
    func_0026BB30();
    func_00183330();
    func_0017C050();
}

extern "C" void func_0017A9E8(void) {
    func_0017A830();
    func_0021FD20();
    func_0017D778();
}

extern "C" void func_0017AA18(void) {
    while (!D_0029C4D8) {
        func_0017A9E8();
    }
}
