#ifndef GAME_WADENTRY_H
#define GAME_WADENTRY_H

#include "game/serverContext.h"

const unsigned int WAD_RECORD_STACK_CAPACITY = 16;

// func_00178BE8 requests a push. Either func_001789E0 or func_0014F720
// can clear the request and push a record.
extern int D_00333830;
// The records whose entries are being read. The stack grows down and is empty
// when the index reaches its capacity.
extern unsigned int D_00333834;
extern ItemHeader *D_00333838[WAD_RECORD_STACK_CAPACITY];

// func_00185698 registers these handlers by entry type. The two loaders pass
// the entry and its payload. Type 30 reads a tag from a nonempty payload.
extern "C" {
void func_001789E0(WadEntry *entry, const void *payload);
void func_00178BE8(WadEntry *entry, const void *payload);
void func_00178BF8(WadEntry *entry, const void *payload);
void func_00178C70(WadEntry *entry, const void *payload);
void func_00178CF8(WadEntry *entry, const void *payload);
}

#endif
