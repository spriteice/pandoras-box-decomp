#ifndef GAME_IPU_H
#define GAME_IPU_H

// The DMA controller's registers for the IPU, the picture decoder. Channel 3
// takes data from it and channel 4 sends data to it.
const unsigned int DMA3_CONTROL = 0x1000B000;
const unsigned int DMA3_COUNT = 0x1000B020;
const unsigned int DMA4_CONTROL = 0x1000B400;
const unsigned int DMA4_COUNT = 0x1000B420;
const unsigned int DMA_ENABLE_WRITE = 0x1000F590;

const unsigned int DMA_BUSY = 0x100;        // in a channel's control
const unsigned int DMA_SUSPEND = 0x10000;   // in the enable register

// What sceIpuStopDMA saves for sceIpuRestartDMA, nine words.
struct IpuDmaState {
    char pad0[0x24];                // 0x0
};

extern "C" {
// Sony's IPU library (libipu), placed in the library region by tools/libid.py
// (docs/libraries.md).
void sceIpuInit(void);
void sceIpuStopDMA(IpuDmaState *state);
int sceIpuSync(int mode, unsigned short timeout);

// Set up a DMA channel, and send count units of 16 bytes by one.
void func_0026ED20(int channel, int direction, int, int, int, int, int);
void func_0026ED68(int channel, void *address, unsigned int count);
// Write the display packet of a picture, for video type 0 and for the others.
void func_0026EEB0(void *packet, void *frame, int blocksWide, int blocksHigh, int);
void func_0026F080(void *packet, void *frame, int blocksWide, int blocksHigh, int);
void func_0026D330(void);
}

#endif
