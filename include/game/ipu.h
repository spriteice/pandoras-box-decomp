#ifndef GAME_IPU_H
#define GAME_IPU_H

// The registers of the IPU, the picture decoder, and the DMA controller's
// registers for it. Channel 3 takes data from it and channel 4 sends data to it.
const unsigned int IPU_COMMAND = 0x10002000;
const unsigned int IPU_CONTROL = 0x10002010;
const unsigned int DMA3_CONTROL = 0x1000B000;
const unsigned int DMA3_ADDRESS = 0x1000B010;
const unsigned int DMA3_COUNT = 0x1000B020;
const unsigned int DMA4_CONTROL = 0x1000B400;
const unsigned int DMA4_ADDRESS = 0x1000B410;
const unsigned int DMA4_COUNT = 0x1000B420;
const unsigned int DMA_ENABLE_WRITE = 0x1000F590;

const unsigned int IPU_ERROR = 0x4000;      // error code detected in IPU_CONTROL
const unsigned int IPU_RESET = 0x40000000;
const unsigned int IPU_BUSY = 0x80000000;
const unsigned int DMA_BUSY = 0x100;        // in a channel's control
const unsigned int DMA_SUSPEND = 0x10000;   // in the enable register

const int DMA_FROM_IPU = 3;
const int DMA_TO_IPU = 4;

const int IPU_SYNC_WAIT = 0;
const int IPU_SYNC_POLL = 1;                // report whether the IPU is busy

// GS pixel storage modes PSMCT32 and PSMCT16.
const int GS_PIXELS_32 = 0;
const int GS_PIXELS_16 = 2;

// What sceIpuStopDMA saves for sceIpuRestartDMA, nine words.
struct IpuDmaState {
    char pad0[0x24];                // 0x0
};

extern "C" {
// Sony's IPU library (libipu), placed in the library region by tools/libid.py
// (docs/libraries.md).
void sceIpuInit(void);
void sceIpuStopDMA(IpuDmaState *state);
void sceIpuRestartDMA(IpuDmaState *state);
// Mode 0 waits, mode 1 polls. This version ignores the second argument.
int sceIpuSync(int mode, unsigned short);

// Reset ten words to 1 and clear two more, perhaps the state of the DMA channels.
void func_0026ECD8(void);
// Save the channel control bits for the next transfer and set the DMA
// controller's skip and transfer counts for interleaved mode.
void func_0026ED20(int channel, int fromMemory, int tagTransfer, int tagInterrupt,
                   int interleave, int skipQwords, int transferQwords);
// Start a transfer in the configured direction. Counts are in 16-byte units.
void func_0026ED68(int channel, void *address, unsigned int qwords);

// Point the upload packet at a frame buffer of the GS.
void func_0026EE80(unsigned int packet, int frameBuffer, int bufferWidth, int pixels);

// Write the packet that uploads a picture to the GS, with one transfer for each
// block or for each column of blocks. pixels is one of the GS's numbers.
void func_0026EEB0(unsigned int packet, unsigned int frame, unsigned int blocksWide,
                   unsigned int blocksHigh, int pixels);
void func_0026F080(unsigned int packet, unsigned int frame, unsigned int blocksWide,
                   unsigned int blocksHigh, int pixels);
}

#endif
