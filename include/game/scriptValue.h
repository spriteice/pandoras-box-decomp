#ifndef GAME_SCRIPTVALUE_H
#define GAME_SCRIPTVALUE_H

#include "game/assert.h"
#include "game/heap.h"

// ActionScript types handled by the conversions. ACTION_PUSH reads a string
// for SCRIPT_STRING and treats every other type as a float.
enum ScriptValueType {
    SCRIPT_STRING = 0,
    SCRIPT_FLOAT = 1,
    SCRIPT_NULL = 2,
    SCRIPT_BOOLEAN = 5,            // conversions read the low byte
    SCRIPT_INTEGER = 7,
};

// One variable. The node owns both strings.
struct ScriptVariable {
    char *name;                    // 0x0
    char *value;                   // 0x4
    ScriptVariable *next;          // 0x8
};

const int SCRIPT_BUCKET_COUNT = 357;

// Variables by name, with every value kept as text.
struct ScriptVariableTable {
    ScriptVariable **buckets;      // 0x0  array of chain heads, or null

    ScriptVariableTable();
    ~ScriptVariableTable();
    unsigned int func_00144040(const unsigned char *name);
    int func_00144088(const unsigned char *name, int *type, char **value);
    int func_00144138(const unsigned char *name, int type, const void *data);
};

struct ScriptStackEntry {
    unsigned short type;           // 0x0
    unsigned short offset;         // 0x2  of the value in the stack's data
};

// The interpreter's value stack. Nothing checks for an overflow.
struct ScriptStack {
    ScriptStackEntry entries[256]; // 0x0
    unsigned char data[0x800];     // 0x400
    int count;                     // 0xC00  entries in use
    int used;                      // 0xC04  bytes of data in use

    void func_00144278(int type, const void *value);
    void func_001443C8(int value);
    void func_00144410(float value);
    void func_00144450(const char *text, int size);

    // Remove the last entry and give its type and a pointer to its data, which a later push
    // can write over. Nothing checks for an empty stack. The padded label after ACTION_IF
    // and the stores of both results to the stack in each conversion suggest an assert.
    void Pop(int *type, const void **value) {
        GAME_ASSERT();
        count--;
        used = entries[count].offset;
        *type = entries[count].type;
        *value = data + used;
    }

    // Discard the last entry. The padded label after ACTION_POP suggests an assert.
    void Drop() {
        GAME_ASSERT();
        count--;
        used = entries[count].offset;
    }
};

struct ScriptPlayer;

// The text of a number, in D_00304928.
extern "C" char *func_001439A0(int value);
extern "C" char *func_00143A18(float value);
extern "C" float func_00143B38(const char *text);
// Step over a string in the byte code. The length includes the terminator.
extern "C" char *func_00143C08(unsigned char **stream, int *length);
extern "C" void *func_00143C58(unsigned int size);
extern "C" void func_00143C78(void *p);
// A value as a boolean, an integer, a float or a new string. The first returns the byte of
// a boolean unchanged, so its result can be other than 0 and 1.
extern "C" int func_00143C98(int type, const void *data);
extern "C" int func_00143D70(int type, const void *data);
extern "C" float func_00143E00(int type, const void *data);
extern "C" char *func_00143E98(int type, const void *data);

// Allocate from five pools of fixed sizes, and free.
extern "C" void *func_0014C278(unsigned int size);
extern "C" void func_0014C2F0(void *p);

// Pop a value and convert it.
extern "C" int func_00144520(ScriptPlayer *player);
extern "C" float func_00144578(ScriptPlayer *player);
extern "C" int func_001445D0(ScriptPlayer *player);
extern "C" char *func_00144628(ScriptPlayer *player);

// Pool of the bucket arrays.
extern Pool *D_0029C06C;

const int NUMBER_TEXT_SIZE = 32;
extern char D_00304928[NUMBER_TEXT_SIZE];

#endif
