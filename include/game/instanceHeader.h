#ifndef GAME_INSTANCEHEADER_H
#define GAME_INSTANCEHEADER_H

#include "game/vector.h"

// The file and the packed payload use ordinary floats with word alignment.
struct FileRow {
    float x;                       // 0x0
    float y;                       // 0x4
    float z;                       // 0x8
    float w;                       // 0xC

    FileRow() {}
};

struct FileBasis {
    FileRow rows[3];               // 0x0

    FileBasis() {}
};

struct FileMatrix {
    FileRow x;                     // 0x0
    FileRow y;                     // 0x10
    FileRow z;                     // 0x20
    FileRow w;                     // 0x30

    FileMatrix() {}
};

struct InstanceRecord {
    unsigned int tag;              // 0x0
    char pad4[4];                  // 0x4
    unsigned short number;         // 0x8
    unsigned short unkA;           // 0xA
    char padC[4];                  // 0xC
    FileMatrix matrix;             // 0x10
};

// The two low bits of the packed word describe the rows at the address.
enum MatrixStorage {
    MATRIX_IDENTITY = 0,
    MATRIX_TRANSLATION = 1,
    MATRIX_BASIS = 2,
    MATRIX_FULL = 3
};

const unsigned int MATRIX_STORAGE_MASK = 3;

extern "C" unsigned int func_0012FA08(const FileMatrix *matrix);
extern "C" void func_0012FD28(unsigned int packed, Matrix *out);

struct ItemHeader {
    unsigned int tag;              // 0x0

    unsigned int Type() const {
        return (tag & 0x0FFFFFFF) >> 16;
    }

    bool IsType(unsigned int type) const {
        return Type() == type;
    }
};

struct InstanceHeader : ItemHeader {
    void *unk4;                    // 0x4
    short number;                  // 0x8
    short unkA;                    // 0xA
    unsigned int packed;           // 0xC

    void func_0012FEB8(Matrix *out) const;
    void func_0012FED8();
    InstanceHeader(const InstanceRecord *record, void *p);
    InstanceHeader(unsigned int tag, void *p);
};

#endif
