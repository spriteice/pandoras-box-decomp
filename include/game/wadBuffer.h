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

static inline void AppendFloat(float value) {
    *(float *)(D_00304714 + D_00304718) = value;
    D_00304718 += sizeof(float);
    D_00304710 += sizeof(float);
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
// Start an entry of a header or server record.
void func_0017C790(const char *name, unsigned int type, unsigned int id, unsigned int flags);
// Start a material entry. func_00153728 reads the part count at 0x34
// and takes that many parts starting at 0x38.
void func_0017C860(const char *name, float f1, float f2, float f3, float f4, float f5,
                   float f6, float f7, float f8, float f9, float f10, int value30, int partCount);
// Append one material part. The two 64-bit masks go low word first.
// func_00153290 copies the last word to DrawPart::flags.
void func_0017CA38(const char *name, unsigned int setHigh, unsigned int setLow,
                   unsigned int keepHigh, unsigned int keepLow, unsigned int flags,
                   float f1, float f2, float f3, float f4, float f5);
// Add a server.
void func_0017CBD0(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic);
// Add a server group.
void func_0017CCB8(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic, unsigned int value14,
                   unsigned int value18);
// Start the entry of an item server.
void func_0017CE00(const char *name, unsigned int type, unsigned int value8, unsigned int valueC,
                   unsigned int magic, unsigned int unshared, const char *parentName,
                   unsigned int flags);
// Finish an entry without handling it, and return its two parts.
void func_0017CF28(WadEntry **entry, const void **payload);
// Create a type's default item server and make it current.
void func_0017CF78(const char *name, unsigned int type);
// Add the servers, their default items and the materials "stencil" and "trail1".
void func_0017D0A0(void);
}

#endif
