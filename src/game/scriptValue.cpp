#include "game/assert.h"
#include "game/camera.h"
#include "game/libc.h"
#include "game/scriptValue.h"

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

extern "C" float func_00143B38(const char *text) {
    int negative = 0;
    float value = 0.0f;
    int fraction = 0;
    float scale = 1.0f;
    char c;
    if (*text == '-') {
        negative = 1;
        text++;
    }
    while ((c = *text++) != 0 && c != '.') {
        value = value * 10.0f + (float)(c - '0');
    }
    if (c == '.') {
        while ((c = *text++) != 0) {
            fraction = fraction * 10 + (c - '0');
            scale *= 10.0f;
        }
    }
    value += (float)fraction / scale;
    if (negative) {
        value = -value;
    }
    return value;
}

extern "C" char *func_00143C08(unsigned char **stream, int *length) {
    unsigned char *start = *stream;
    while (*(*stream)++) {
    }
    if (length) {
        *length = *stream - start;
    }
    return (char *)start;
}

extern "C" void *func_00143C58(unsigned int size) {
    return func_0014C278(size);
}

extern "C" void func_00143C78(void *p) {
    if (p) {
        func_0014C2F0(p);
    }
}

extern "C" bool func_00143C98(int type, const void *data) {
    bool result = false;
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
    char *copy = (char *)func_00143C58(func_00289A28(text) + 1);
    func_00289910(copy, text);
    return copy;
}

ScriptVariableTable::ScriptVariableTable() {
    buckets = 0;
}
