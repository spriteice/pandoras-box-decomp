#ifndef GAME_LIBKERNL_H
#define GAME_LIBKERNL_H

// One transfer from the EE to an address on the I/O processor.
struct SifDmaPacket {
    void *src;                      // 0x0
    int dst;                        // 0x4
    int size;                       // 0x8
    int unkC;                       // 0xC
};

// Sony's EE kernel library (libkernl), placed in the library region by
// tools/libid.py (docs/libraries.md).
extern "C" {
int AddDmacHandler(int channel, void (*handler)(void), int next);
// The handler argument is inferred from the interrupt cause. Both video handlers ignore it.
int AddIntcHandler(int cause, int (*handler)(int), int next);
int RemoveIntcHandler(int cause, int id);
int EnableIntc(int cause);
int DisableIntc(int cause);
int DIntr(void);
int EIntr(void);
void FlushCache(int mode);
void iFlushCache(int mode);
int sceSifSetDma(SifDmaPacket *packets, int count);
int sceSifDmaStat(int id);
}

// Complete pending memory accesses before enabling interrupts again.
inline void EndInterrupt() {
    asm volatile("sync\n\tei" : : : "memory");
}

#endif
