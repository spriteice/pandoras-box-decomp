#ifndef GAME_SCRIPTVALUE_H
#define GAME_SCRIPTVALUE_H

// Stack and property types handled by the conversions. The numbers and
// action 0x96 in func_001452F8, which reads a string for type 0 and otherwise a float,
// suggest ActionScript.
enum ScriptValueType {
    SCRIPT_STRING = 0,
    SCRIPT_FLOAT = 1,
    SCRIPT_NULL = 2,
    SCRIPT_BOOLEAN = 5,            // conversions read the low byte
    SCRIPT_INTEGER = 7,
};

struct ScriptVariable;

// Variables by name. func_00144040 hashes the name modulo 357.
struct ScriptVariableTable {
    ScriptVariable **buckets;      // 0x0  array of chain heads, or null

    ScriptVariableTable();
};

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

const int NUMBER_TEXT_SIZE = 32;
extern char D_00304928[NUMBER_TEXT_SIZE];

#endif
