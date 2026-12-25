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

const int DMA_FROM_IPU = 3;
const int DMA_TO_IPU = 4;

const int IPU_SYNC_POLL = 1;                // report whether the IPU is busy

// The GS's numbers for pixels of 32 and 16 bits.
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
// Mode 0 waits, mode 1 polls. This version ignores the second argument.
int sceIpuSync(int mode, unsigned short);

// DMA helpers that lie just before libmpeg. The first one sets a channel's
// control bits and the two counts of the register for interleaved transfers. The
// second one sends data. Counts are in units of 16 bytes.
void func_0026ED20(int channel, int fromMemory, int tagTransfer, int tagInterrupt,
                   int interleave, int skipQwords, int transferQwords);
void func_0026ED68(int channel, void *address, unsigned int qwords);

// Write the packet that uploads a picture to the GS, with one transfer for each
// block or for each column of blocks. pixels is one of the GS's numbers.
void func_0026EEB0(unsigned int packet, unsigned int frame, unsigned int blocksWide,
                   unsigned int blocksHigh, int pixels);
void func_0026F080(unsigned int packet, unsigned int frame, unsigned int blocksWide,
                   unsigned int blocksHigh, int pixels);
}

#endif
