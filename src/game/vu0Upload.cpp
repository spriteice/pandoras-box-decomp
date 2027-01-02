#include "game/vu0Upload.h"
#include "game/dmaChannel.h"

// Wait until the DMA condition of COP0 says that every channel in the
// controller's condition mask has finished. The unpadded loop head puts the
// wait in assembly.
static inline void WaitForVif0() {
    asm volatile(".set noreorder\n"
                 "1: nop\n nop\n nop\n nop\n nop\n"
                 "bc0f 1b\n"
                 "nop\n nop\n nop\n"
                 ".set reorder");
}

// Upload the VU0 program and its data through VIF0. No start of the program
// has been found.
void func_001838D0(void) {
    const unsigned int vif0 = 1 << DMA_VIF0;
    *(volatile unsigned int *)DMA0_COUNT = 0;
    *(volatile unsigned int *)DMA0_TAG_ADDRESS = (unsigned int)&D_002B0F00;
    *(volatile unsigned int *)DMA_CONDITION_MASK = vif0;
    *(volatile unsigned int *)DMA_STATUS = vif0;
    *(volatile unsigned int *)DMA0_CONTROL = DMA_FROM_MEMORY | DMA_CHAIN | DMA_TRANSFER_TAG | DMA_BUSY;
    WaitForVif0();
}
