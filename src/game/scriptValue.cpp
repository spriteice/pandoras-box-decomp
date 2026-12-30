#include "game/assert.h"
#include "game/camera.h"
#include "game/libc.h"
#include "game/scriptPlayer.h"
#include "game/scriptValue.h"

// Write a decimal integer backwards into the shared buffer and return its first character.
extern "C" char *func_001439A0(int value) {
    int negative = 0;
    if (value < 0) {
        negative = 1;
        value = -value;
    }
    int i = NUMBER_TEXT_SIZE - 1;
    D_00304928[i] = 0;
    do {
        D_00304928[--i] = value % 10 + '0';
        value /= 10;
    } while (value > 0);
    if (negative) {
        D_00304928[--i] = '-';
    }
    return &D_00304928[i];
}

// The text of a float with up to three decimals, cut off and not rounded. Zeros directly
// after the point are lost (1.0625 gives "1.62"). Between -1 and 0 the sign is lost too,
// and the negative fraction gives at most one wrong character after the point.
extern "C" char *func_00143A18(float value) {
    int negative = 0;
    int whole = (int)value;
    int fraction = (int)((value - (float)whole) * 1000.0f);
    if (whole < 0) {
        negative = 1;
        whole = -whole;
        fraction = -fraction;
    }
    int i = NUMBER_TEXT_SIZE - 1;
    D_00304928[i] = 0;
    if (fraction != 0) {
        do {
            int digit = fraction % 10;
            if (digit != 0 || i < NUMBER_TEXT_SIZE - 1) {
                D_00304928[--i] = digit + '0';
            }
            fraction /= 10;
        } while (fraction > 0);
        D_00304928[--i] = '.';
    }
    do {
        D_00304928[--i] = whole % 10 + '0';
        whole /= 10;
    } while (whole > 0);
    if (negative) {
        D_00304928[--i] = '-';
    }
    return &D_00304928[i];
}

// Read a decimal with an optional minus sign. Neither loop checks for non-digits.
extern "C" float func_00143B38(const char *text) {
    float value = 0.0f;
    int negative = 0;
    int fraction = 0;
    float scale = 1.0f;
    if (*text == '-') {
        negative = 1;
        text++;
    }
    char c;
    while ((c = *text) && c != '.') {
        value = value * 10.0f + (float)(c - '0');
        text++;
    }
    if (*text == '.') {
        text++;
        while ((c = *text)) {
            fraction = fraction * 10 + (c - '0');
            scale *= 10.0f;
            text++;
        }
        value += (float)fraction / scale;
    }
    return negative ? -value : value;
}

// Return the string at the cursor and advance past its terminator, counting it in the length.
extern "C" char *func_00143C08(unsigned char **stream, int *length) {
    unsigned char *start = *stream;
    while (*(*stream)++) {
    }
    if (length) {
        *length = *stream - start;
    }
    return (char *)start;
}

// Allocate space for a script string from the fixed-size pools.
extern "C" void *func_00143C58(unsigned int size) {
    return func_0014C278(size);
}

// Return a non-null string to its pool.
extern "C" void func_00143C78(void *p) {
    if (p) {
        func_0014C2F0(p);
    }
}

// Read a truth value. Boolean bytes pass through unchanged. Strings other than
// "true" and "false", in any case, are read as numbers.
extern "C" int func_00143C98(int type, const void *data) {
    unsigned char result = 0;
    switch (type) {
    case SCRIPT_STRING:
        if (func_0028D270((const char *)data, "true") == 0) {
            result = 1;
        } else if (func_0028D270((const char *)data, "false") == 0) {
            result = 0;
        } else {
            result = func_00143B38((const char *)data) != 0.0f;
        }
        break;
    case SCRIPT_FLOAT:
        result = *(const float *)data != 0.0f;
        break;
    case SCRIPT_INTEGER:
        result = *(const int *)data != 0;
        break;
    case SCRIPT_BOOLEAN:
        result = *(const unsigned char *)data;
        break;
    case SCRIPT_NULL:
        result = 0;
        break;
    }
    return result;
}

// Convert to an integer. A string's prefix selects the base.
extern "C" int func_00143D70(int type, const void *data) {
    int result = 0;
    switch (type) {
    case SCRIPT_STRING: {
        char *end;
        result = (int)func_00291078((const char *)data, &end, 0);
        break;
    }
    case SCRIPT_FLOAT:
        result = (int)*(const float *)data;
        break;
    case SCRIPT_INTEGER:
        result = *(const int *)data;
        break;
    case SCRIPT_BOOLEAN:
        result = *(const unsigned char *)data != 0;
        break;
    case SCRIPT_NULL:
        result = 0;
        break;
    }
    return result;
}

// Convert to a float. The padded return label suggests an assert for unknown types.
extern "C" float func_00143E00(int type, const void *data) {
    float result = 0.0f;
    switch (type) {
    case SCRIPT_STRING:
        result = func_00143B38((const char *)data);
        break;
    case SCRIPT_FLOAT:
        result = *(const float *)data;
        break;
    case SCRIPT_INTEGER:
        result = (float)*(const int *)data;
        break;
    case SCRIPT_BOOLEAN:
        result = *(const unsigned char *)data ? 1.0f : 0.0f;
        break;
    case SCRIPT_NULL:
        result = 0.0f;
        break;
    default:
        GAME_ASSERT();
    }
    return result;
}

// Allocate a copy of the value's text, empty for a null string. The padded label
// before the length call suggests an assert for unknown types.
extern "C" char *func_00143E98(int type, const void *data) {
    const char *text = 0;
    switch (type) {
    case SCRIPT_STRING:
        text = data ? (const char *)data : D_002B1300;
        break;
    case SCRIPT_FLOAT:
        text = func_00143A18(*(const float *)data);
        break;
    case SCRIPT_INTEGER:
        text = func_001439A0(*(const int *)data);
        break;
    case SCRIPT_BOOLEAN:
        text = *(const unsigned char *)data ? "true" : "false";
        break;
    case SCRIPT_NULL:
        text = "0";
        break;
    default:
        GAME_ASSERT();
    }
    char *copy = (char *)func_00143C58(strlen(text) + 1);
    strcpy(copy, text);
    return copy;
}

// Start with no buckets. The first assignment allocates all 357 chain heads.
ScriptVariableTable::ScriptVariableTable() {
    buckets = 0;
}

// Free each name, value and node, then return the bucket array to its pool.
ScriptVariableTable::~ScriptVariableTable() {
    if (buckets) {
        for (int i = 0; i < SCRIPT_BUCKET_COUNT; i++) {
            ScriptVariable *node = buckets[i];
            while (node) {
                ScriptVariable *next = node->next;
                func_00143C78(node->name);
                func_00143C78(node->value);
                func_0014C2F0(node);
                node = next;
            }
        }
        func_0013DB18(D_0029C06C, buckets);
    }
}

// Hash the bytes of a name to select its bucket.
unsigned int ScriptVariableTable::func_00144040(const unsigned char *name) {
    unsigned int hash = 0;
    while (*name) {
        hash = hash * 31 + *name;
        name++;
    }
    return hash % SCRIPT_BUCKET_COUNT;
}

// Find a variable. A hit returns 0 and gives the node's own text, always as a string.
// A miss returns 1 and leaves both outputs alone.
int ScriptVariableTable::func_00144088(const unsigned char *name, int *type, char **value) {
    if (!buckets) {
        return 1;
    }
    ScriptVariable *node = buckets[func_00144040(name)];
    while (node) {
        if (strcmp((const char *)name, node->name) == 0) {
            *type = SCRIPT_STRING;
            *value = node->value;
            return 0;
        }
        node = node->next;
    }
    return 1;
}

// Replace the value or add a node at the head of the chain. Both paths return 0.
// Nothing checks for a failed allocation.
int ScriptVariableTable::func_00144138(const unsigned char *name, int type, const void *data) {
    if (!buckets) {
        buckets = static_cast<ScriptVariable **>(func_0013DA10(D_0029C06C));
        for (int i = 0; i < SCRIPT_BUCKET_COUNT; i++) {
            buckets[i] = 0;
        }
    }
    unsigned int hash = func_00144040(name);
    ScriptVariable *node = buckets[hash];
    while (node) {
        if (strcmp((const char *)name, node->name) == 0) {
            func_00143C78(node->value);
            node->value = func_00143E98(type, data);
            return 0;
        }
        node = node->next;
    }
    node = static_cast<ScriptVariable *>(func_0014C278(sizeof(ScriptVariable)));
    node->name = func_00143E98(SCRIPT_STRING, name);
    node->value = func_00143E98(type, data);
    node->next = buckets[hash];
    buckets[hash] = node;
    return 0;
}

const int SCRIPT_WORD_MASK = sizeof(int) - 1;

// Append data and round the space used up to a word. Only the source alignment
// is tested, so even a one-byte boolean at an aligned address copies a whole word.
static inline void CopyScriptData(ScriptStack *stack, const void *src, int size) {
    if (((unsigned int)src & SCRIPT_WORD_MASK) == 0) {
        int *to = reinterpret_cast<int *>(&stack->data[stack->used]);
        const int *from = static_cast<const int *>(src);
        int last = (size - 1) >> 2;
        for (int i = 0; i <= last; i++) {
            to[i] = from[i];
        }
    } else {
        unsigned char *to = &stack->data[stack->used];
        const unsigned char *from = static_cast<const unsigned char *>(src);
        for (int i = 0; i < size; i++) {
            to[i] = from[i];
        }
    }
    stack->used += (size + SCRIPT_WORD_MASK) & ~SCRIPT_WORD_MASK;
}

// Push a type and copy its value if it has one. Type 9 takes a word but its
// meaning is unknown. None of the pushes checks for stack overflow.
void ScriptStack::func_00144278(int type, const void *value) {
    int size = 0;
    switch (type) {
    case SCRIPT_STRING:
        if (!value) {
            value = "(NULL)";
        }
        size = strlen(static_cast<const char *>(value)) + 1;
        break;
    case SCRIPT_FLOAT:
    case SCRIPT_INTEGER:
    case 9:
        size = sizeof(int);
        break;
    case SCRIPT_BOOLEAN:
        size = sizeof(unsigned char);
        break;
    }
    entries[count].type = type;
    entries[count].offset = used;
    count++;
    if (size) {
        CopyScriptData(this, value, size);
    }
}

// Push a boolean as a whole word. The interpreter passes 0 or 1.
void ScriptStack::func_001443C8(int value) {
    entries[count].type = SCRIPT_BOOLEAN;
    entries[count].offset = used;
    count++;
    *reinterpret_cast<int *>(data + used) = value;
    used += 4;
}

// Push a float directly into the stack's data.
void ScriptStack::func_00144410(float value) {
    entries[count].type = SCRIPT_FLOAT;
    entries[count].offset = used;
    count++;
    *reinterpret_cast<float *>(data + used) = value;
    used += 4;
}

// Push a string whose size includes the terminator. A null pointer changes
// the text to "(NULL)" but keeps the caller's size.
void ScriptStack::func_00144450(const char *text, int size) {
    entries[count].type = SCRIPT_STRING;
    entries[count].offset = used;
    count++;
    if (!text) {
        text = "(NULL)";
    }
    CopyScriptData(this, text, size);
}

// Pop the top value and convert it to a truth value. A boolean's byte stays as it is.
extern "C" int func_00144520(ScriptPlayer *player) {
    int type;
    const void *data;
    player->stack.Pop(&type, &data);
    return func_00143C98(type, data);
}

// Pop the top value and convert it to a float.
extern "C" float func_00144578(ScriptPlayer *player) {
    int type;
    const void *data;
    player->stack.Pop(&type, &data);
    return func_00143E00(type, data);
}

// Pop the top value and convert it to an integer.
extern "C" int func_001445D0(ScriptPlayer *player) {
    int type;
    const void *data;
    player->stack.Pop(&type, &data);
    return func_00143D70(type, data);
}

// Pop the top value and return a newly allocated copy of its text.
extern "C" char *func_00144628(ScriptPlayer *player) {
    int type;
    const void *data;
    player->stack.Pop(&type, &data);
    return func_00143E98(type, data);
}
