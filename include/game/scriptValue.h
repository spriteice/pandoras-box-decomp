#ifndef GAME_SCRIPTVALUE_H
#define GAME_SCRIPTVALUE_H

// The types of a value on the script interpreter's stack. The numbers fit the push
// action of Flash's ActionScript, which is a guess. func_00143C98 and the three
// conversions after it take the type and the address of the value.
enum ScriptValueType {
    SCRIPT_STRING = 0,
    SCRIPT_FLOAT = 1,
    SCRIPT_NULL = 2,
    SCRIPT_UNDEFINED = 3,
    SCRIPT_REGISTER = 4,
    SCRIPT_BOOLEAN = 5,            // one byte
    SCRIPT_DOUBLE = 6,
    SCRIPT_INTEGER = 7,
};

struct ScriptVariable;

// Variables by name. The destructor func_00143F78 frees 357 chains of buckets.
struct ScriptVariableTable {
    ScriptVariable **buckets;      // 0x0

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
// A value as a boolean, an integer, a float or a new string.
extern "C" bool func_00143C98(int type, const void *data);
extern "C" int func_00143D70(int type, const void *data);
extern "C" float func_00143E00(int type, const void *data);
extern "C" char *func_00143E98(int type, const void *data);

// Allocate from five pools of fixed sizes, and free.
extern "C" void *func_0014C278(unsigned int size);
extern "C" void func_0014C2F0(void *p);

const int NUMBER_TEXT_SIZE = 32;
extern char D_00304928[NUMBER_TEXT_SIZE];

#endif
