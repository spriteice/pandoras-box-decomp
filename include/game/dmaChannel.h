#ifndef GAME_DMACHANNEL_H
#define GAME_DMACHANNEL_H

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
