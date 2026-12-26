#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

#include "game/func_0013E2C8.h"
#include "game/serverContext.h"

// The type 9 name prefix "RCM_" precedes "Camera Server" in the original constants.
const unsigned int CAMERA_TYPE = 9;
const int CAMERA_NAME_SIZE = 24;
const int CAMERA_ELEMENT_COUNT = 12;

extern "C" const char D_002B1300[];
extern "C" const char D_002B16B0[];
extern "C" const char D_002B16B8[];

// Return the sine and write the cosine of the same angle.
extern "C" float func_00183B88(float angle, float *cosine);

struct CameraElementName {
    char text[CAMERA_NAME_SIZE];    // 0x0

    // Leave the name for the copy from the record.
    CameraElementName() {}

    // With this getter the search adds the record base before the name offset.
    const char *Text() const {
        return text;
    }
};

// The name gives the element an implicit constructor, out of line at 0023B5B0.
// func_001EDD28 compares the name, then tests unk1C or takes unk18 in place of
// the header's default.
struct CameraElement {
    CameraElementName name;         // 0x0
    float unk18;                    // 0x18
    int unk1C;                      // 0x1C
};

struct CameraSettings {
    float fov;                      // 0x0  in radians
    char pad4[0xC];                 // 0x4
    float unk10;                    // 0x10
    float unk14;                    // 0x14  at most unk10
    float unk18;                    // 0x18
    float unk1C;                    // 0x1C  at most unk18
    char pad20[8];                  // 0x20
    float unk28;                    // 0x28
    float unk2C;                    // 0x2C  at most unk28
    float unk30;                    // 0x30  at most unk34
    float unk34;                    // 0x34
    char pad38[0x10];               // 0x38
    float unk48;                    // 0x48  default for CameraElement::unk18
    char pad4C[0x10];               // 0x4C
};

// The record copy reads and writes even the last word of this block as unaligned.
struct CameraParams {
    CameraSettings settings __attribute__((packed)); // 0x0
};

struct CameraRecord : InstanceRecord {
    char name[CAMERA_NAME_SIZE];    // 0x50
    char pad68[8];                  // 0x68
    CameraParams params;            // 0x70
    CameraElement elements[CAMERA_ELEMENT_COUNT]; // 0xCC
};

struct CameraHeader : InstanceHeader {
    CameraParams params;            // 0x10
    int count;                      // 0x6C
    CameraElement *elements;        // 0x70
    Record_0013E318 *unk74;         // 0x74
    char name[CAMERA_NAME_SIZE];    // 0x78
    char recordName[CAMERA_NAME_SIZE]; // 0x90

    CameraHeader(const char *name);
    CameraHeader(const WadEntry *entry, const CameraRecord *record);

    // Headers come from the current heap.
    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
};

struct Camera : PlacedInstance {
    Matrix matrixB0;                // 0xB0
    unsigned long unkF0;            // 0xF0
    float fov;                      // 0xF8
    float unkFC;                    // 0xFC
    int unk100;                     // 0x100
    int unk104;                     // 0x104
    int unk108;                     // 0x108
    float unk10C;                   // 0x10C
    float unk110;                   // 0x110
    int unk114;                     // 0x114
    int unk118;                     // 0x118

    Camera(CameraHeader *header);
    ~Camera();
    ServerItem3 *func_0013EBA8();
    void Bind();
    float func_0013EC48();

    // The instance stores its header through the base type.
    CameraHeader *Header() const {
        return static_cast<CameraHeader *>(header);
    }

    void *operator new(unsigned int size);

    // Slot 19 supplies its own pool.
    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    // The server returns the instance to its pool.
    void operator delete(void *) {}
};

#endif
