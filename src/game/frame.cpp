#include "game/frame.h"
#include "game/pad.h"
#include "game/packet.h"
#include "game/primInstance.h"
#include "game/serverFactory.h"
#include "game/startup.h"
#include "game/timeStep.h"
#include "game/vid.h"

const unsigned int FRAME_PACKET_SIZE = 0x300;

extern "C" FrameCallback func_00179EF0(FrameCallback callback) {
    FrameCallback previous = D_0029C4D4;
    D_0029C4D4 = callback;
    return previous;
}

// Start a frame: note the time, build the packets, record how much the last frame
// used of the render arena and read the pads. The results of the second timer read
// and of timer 1 are not used.
void Class_002BB348::Slot3() {
    func_0017A380();
    D_00334F4C = ReadTimer0();
    ReadTimer0();
    ReadTimer1();
    func_001401A0();
    D_00333978 = D_00331060;
    if (D_0033397C < D_00331060) {
        D_0033397C = D_00331060;
    }
    D_00331060 = 0;
    func_0017C398();
}

void Class_002BB348::Slot2() {
    CountingServer::Slot2();
    packet = new Class_002BFD10(FRAME_PACKET_SIZE);
}

// Flip, call the frame callback and send the new frame's packets.
extern "C" void func_0017A0E0(void) {
    D_0032F1B4 &= ~TIME_GS_FINISH;
    if (D_00334F50) {
        func_00140948();
    }
    D_0029C7D0 = GS_FINISH_PENDING;
    D_0032F1B4 |= TIME_GS_FINISH;
    vid::Flip();
    D_0032F1B4 &= ~8;
    if (D_0029C4D4) {
        D_0029C4D4();
    }
    func_001403C8();
    D_00334F54 = ReadTimer0();
    D_0029C7DC ^= 1;
}

extern "C" void func_0017A1D0(int target) {
    if (target == -1) {
        target = D_0029C7D4 + 1;
    }
    if (D_0029C7D4 < target) {
        do {
            BusyWait(2000);
        } while (D_0029C7D4 < target);
    } else if (D_0029C664 == 0) {
        int next = D_0029C7D4 + 1;
        do {
            BusyWait(2000);
        } while (D_0029C7D4 < next);
    }
    D_0029C7D4 = 0;
}

// End a frame: chain the packets, wait for the last ones and for the vblank, and
// flip. The padded label of the test for the GS shows the assert.
void Class_002BD7C8::Slot3() {
    func_001837D8();
    func_0013FE10();
    func_0021FDA0();
    int now = ReadTimer0();
    D_0029C668 = now - D_00334F4C;
    while (D_0029C7D0 == GS_FINISH_PENDING) {
        BusyWait(20000);
        GAME_ASSERT();
    }
    func_0017A1D0(D_0029C654);
    func_0017A0E0();
}

// Only three nops. The original has them in place of a body.
extern "C" void func_0017A380(void) {
    asm("nop");
    asm("nop");
    asm("nop");
}
