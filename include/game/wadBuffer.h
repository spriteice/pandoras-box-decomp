#ifndef GAME_WADBUFFER_H
#define GAME_WADBUFFER_H

#include "game/serverContext.h"

// Wad entries that the game builds in memory and handles at once.
extern char *D_00304714;        // the buffer
extern int D_00304718;          // byte offset of the next write
extern int D_00304710;          // byte count, reset after the header

typedef void (*WadHandler)(WadEntry *entry, const void *payload);

static inline void AppendShort(unsigned short value) {
    *(unsigned short *)(D_00304714 + D_00304718) = value;
    D_00304718 += sizeof(unsigned short);
    D_00304710 += sizeof(unsigned short);
}

static inline void AppendInt(int value) {
    *(int *)(D_00304714 + D_00304718) = value;
    D_00304718 += sizeof(int);
    D_00304710 += sizeof(int);
}

extern "C" {
// The handler of an entry type, or null.
WadHandler func_001863B8(unsigned int type);
// Call the handler if present. Return the header size plus the rounded payload size.
int func_0017C628(WadEntry *entry, const void *payload);
// Append a name.
void func_0017C688(const char *name);
// Start an entry.
void func_0017C6F0(const char *name, unsigned int type, unsigned int flags);
// Add an entry without a payload.
void func_0017C768(const char *name, unsigned int type, unsigned int flags);
// Fill in the size and handle the entry.
void func_0017C808(void);
}

#endif
