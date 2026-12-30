#ifndef GAME_WADENTRY_H
#define GAME_WADENTRY_H

#include "game/serverContext.h"

const unsigned int WAD_RECORD_STACK_CAPACITY = 16;

// Set by func_00178BE8. The next header then becomes the current record.
extern int D_00333830;
// The records whose entries are being read. The stack grows down and is empty
// at its capacity.
extern unsigned int D_00333834;
extern ItemHeader *D_00333838[WAD_RECORD_STACK_CAPACITY];

// The handlers of wad entries that func_00185698 registers.
extern "C" {
void func_001789E0(WadEntry *entry, const ItemHeader *data);
void func_00178BE8(WadEntry *entry, const ItemHeader *data);
void func_00178BF8(WadEntry *entry, const ItemHeader *data);
void func_00178C70(WadEntry *entry, const ItemHeader *data);
void func_00178CF8(WadEntry *entry, const ItemHeader *data);
}

#endif
