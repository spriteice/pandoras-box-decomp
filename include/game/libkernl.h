#ifndef GAME_LIBKERNL_H
#define GAME_LIBKERNL_H

// Sony's EE kernel library (libkernl), placed in the library region by
// tools/libid.py (docs/libraries.md).
extern "C" {
int AddDmacHandler(int channel, void (*handler)(void), int next);
void FlushCache(int mode);
}

#endif
