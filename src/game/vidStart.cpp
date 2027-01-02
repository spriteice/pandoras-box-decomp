#include "game/vid.h"
#include "game/Class_002BA1B0.h"
#include "game/frame.h"
#include "game/libkernl.h"
#include "game/packet.h"
#include "game/primInstance.h"
#include "game/startup.h"

// Bytes in each half of the two packet buffers.
const unsigned int PRIM_PACKET_SIZE = 0x5C800;
const unsigned int UNCHAINED_PACKET_SIZE = 0x200;

int func_00182DD8(int cause) {
    if (*(volatile unsigned long *)GS_CSR & GS_CSR_FINISH) {
        D_0029C7D0 = GS_FINISH_DONE;
        if (D_0032F1B4 & TIME_GS_FINISH) {
            int now = ReadTimer0();
            D_0029C66C = now - D_00334F54;
        }
        *(volatile unsigned long *)GS_CSR = GS_CSR_FINISH;
    }
    EndInterrupt();
    return 0;
}

void func_00182E88(void) {
    D_0029C7C0 = AddIntcHandler(INTC_GS, func_00182DD8, 0);
    *(volatile unsigned long *)GS_CSR = GS_CSR_FINISH | GS_CSR_HSYNC;
    EnableIntc(INTC_GS);
    sceGsPutIMR(func_00279E30() & ~GS_IMR_FINISH);
}

void func_00182EE8(void) {
    sceGsPutIMR(func_00279E30() | GS_IMR_FINISH);
    DisableIntc(INTC_GS);
    RemoveIntcHandler(INTC_GS, D_0029C7C0);
}

int func_00182F28(int cause) {
    D_0029C7D8 ^= 1;
    D_0029C7D4++;
    D_00334F58++;
    EndInterrupt();
    return 0;
}

void func_00182F68(void) {
    while (!sceGsSyncV(0)) {
    }
    D_0029C7C4 = AddIntcHandler(INTC_VBLANK_START, func_00182F28, 0);
    EnableIntc(INTC_VBLANK_START);
}

void func_00182FB0(void) {
    DisableIntc(INTC_VBLANK_START);
    RemoveIntcHandler(INTC_VBLANK_START, D_0029C7C4);
}

// End the packet of D_0032ED5C, which no other packet follows.
extern "C" inline void func_0023E7A8(void) {
    WriteDmaTag(DMA_RET, 0);
}

void func_00182FF0(DisplayMode *mode) {
    if (sceGsSyncV(0)) {
        sceGsSyncV(0);
    }
    func_00183190(mode);
    D_0032F1F0 = 1;
    D_00334F50 = 1;
    D_0032ED58 = 0;
    D_00334F58 = 0;
    D_00331050 = D_00331054 = 0x800;
    func_001832E8();

    D_00331048 = func_0013FCA8(PRIM_PACKET_SIZE, 1, 0, 0);
    D_0032ED5C = func_0013FB48(UNCHAINED_PACKET_SIZE, 1, func_0023E7A8, RENDER_UNCHAINED);
    D_00334F4C = 0;
    D_00334F54 = 0;
    func_00182F68();
    func_00182E88();
    func_00140578();
}

void func_001830D8(DisplayMode *mode, int reset) {
    func_00182EE8();
    int vblank = D_00334F58;
    do {
    } while (D_00334F58 == vblank);
    func_00183190(mode);
    if (reset) {
        func_001832E8();
    }
    func_00182E88();
}
