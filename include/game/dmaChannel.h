#ifndef GAME_DMACHANNEL_H
#define GAME_DMACHANNEL_H

const int DMA_VIF0 = 0;
const int DMA_VIF1 = 1;
const int DMA_GIF = 2;
const int DMA_FROM_SPR = 8;
const int DMA_TO_SPR = 9;

// The registers of one DMA channel. Only the first is used directly.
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
