#ifndef GAME_DMACHANNEL_H
#define GAME_DMACHANNEL_H

const int DMA_VIF0 = 0;
const int DMA_VIF1 = 1;
const int DMA_GIF = 2;
const int DMA_FROM_SPR = 8;
const int DMA_TO_SPR = 9;

// VIF0 and the DMA controller's shared status and condition registers.
const unsigned int DMA0_CONTROL = 0x10008000;
const unsigned int DMA0_COUNT = 0x10008020;
const unsigned int DMA0_TAG_ADDRESS = 0x10008030;
const unsigned int DMA_STATUS = 0x1000E010;
const unsigned int DMA_CONDITION_MASK = 0x1000E020;

// Channel control bits. Starting a transfer sets the busy bit.
const unsigned int DMA_FROM_MEMORY = 0x01;
const unsigned int DMA_CHAIN = 0x04;
const unsigned int DMA_TRANSFER_TAG = 0x40;  // send the upper 64 bits to VIF
const unsigned int DMA_BUSY = 0x100;

// The first register of a DMA channel.
struct DmaChannel {
    unsigned int control;           // 0x0
};

// Sony's DMA library (libdma), placed in the library region by tools/libid.py
// (docs/libraries.md).
extern "C" {
int sceDmaReset(int enable);
DmaChannel *sceDmaGetChan(int channel);
void sceDmaSend(DmaChannel *channel, void *tag);
}

#endif
