#ifndef GAME_SETTING_H
#define GAME_SETTING_H

#include "game/Class_002C03A8.h"
#include "game/assert.h"
#include "game/heap.h"
#include "game/unknown.h"

// Named values that can be changed while the game runs, in groups with a path.
// Probably a debug menu.
struct SettingGroup;

// The kind that the base class of all settings gets. Groups and entries that call a
// function have others.
const int SETTING_KIND_VALUE = 4;

// Codes for the type of a setting's value.
const unsigned int SETTING_FLOAT = 0;
const unsigned int SETTING_INT = 1;
const unsigned int SETTING_UNSIGNED_INT = 2;
const unsigned int SETTING_UNSIGNED_SHORT = 4;

// Settings, their groups and entries that call a function share this base. Both
// constructors are still in assembly.
struct Class_002C0458 {
    // Neither this destructor nor that of Class_002C0308 acts on the delete flag.
    void operator delete(void *) {}

    unsigned int nameHash;         // 0x0  SetName stores 0xFFFFFFFF for a null name
    SettingGroup *group;           // 0x4  the group that holds it, or null
    unsigned int flags;            // 0x8  constructors set bit 0 and put the kind in bits 1 to 4

    Class_002C0458(const char *name, int kind);
    Class_002C0458(unsigned int hash, int kind);
    virtual ~Class_002C0458();
    // Set the hash from a name, or directly.
    virtual void SetName(const char *name);
    virtual void SetHash(unsigned int hash);
};

// How a setting holds its value. With a bit count, the value is a field inside a word,
// stored with the offset added.
struct SettingBits {
    unsigned int type : 4;
    unsigned int bits4 : 1;        // set by func_00116BB0
    unsigned int bits5 : 9;
    unsigned int shift : 5;
    unsigned int count : 4;
    unsigned int offset : 4;
    unsigned int callback : 5;     // index into D_0029C680 after loading, zero skips the call
};

union SettingFormat {
    unsigned int word;
    SettingBits bits;

    unsigned int Shift() const {
        return bits.shift;
    }
    unsigned int Count() const {
        return bits.count;
    }
    unsigned int Offset() const {
        return bits.offset;
    }
};

struct SettingBytes {
    unsigned char bytes[4];
};

extern "C" {
// Add an entry to the group at this path, which must exist.
void func_0017D948(Class_002C0458 *setting, const char *path);
// Write the word at the source, plus the offset, into a bit field of the target.
void func_0017D970(const void *source, void *target, int shift, unsigned int count, int offset);
// Read a bit field and take the offset away.
int func_0017DA78(const void *source, int shift, unsigned int count, int offset);
}

// Copy the four bytes into a local word, probably because the address can be unaligned.
inline int ReadSettingBits(const void *address, const SettingFormat &format) {
    unsigned int word;
    const unsigned char *bytes = static_cast<const unsigned char *>(address);
    reinterpret_cast<SettingBytes &>(word).bytes[0] = bytes[0];
    reinterpret_cast<SettingBytes &>(word).bytes[1] = bytes[1];
    reinterpret_cast<SettingBytes &>(word).bytes[2] = bytes[2];
    reinterpret_cast<SettingBytes &>(word).bytes[3] = bytes[3];
    return func_0017DA78(&word, format.Shift(), format.Count(), format.Offset());
}

// A setting for one value. The derived classes hold the pointer to it.
struct Class_002C0308 : Class_002C0458 {
    int unk10;                     // 0x10
    SettingFormat format;          // 0x14

    Class_002C0308(const char *name) : Class_002C0458(name, SETTING_KIND_VALUE) {
        unk10 = 0;
    }
    Class_002C0308(unsigned int hash) : Class_002C0458(hash, SETTING_KIND_VALUE) {
        unk10 = 0;
    }

    virtual ~Class_002C0308() {}
    virtual void Slot4();
    virtual float GetFloat() {
        return 0.0f;
    }
    virtual int GetInt() {
        return 0;
    }
    // The string setting returns its value pointer. Whether the result was const is
    // unknown.
    virtual const char *GetString() {
        return 0;
    }
    virtual void SetFloat(float) {}
    virtual void SetInt(int) {}
    virtual void Slot10() {}
    virtual void Slot11() {}
    // Set the address of the value.
    virtual void SetValue(void *address) = 0;
    // Pass the value through the stream, which saves or loads it. The string setting
    // that holds a hash always loads.
    virtual void Transfer(Class_002C03A8 *stream, int) = 0;
};

// The settings for one number. The next four classes differ only in the number's type,
// their type code and their pool, so the original probably has a template here.
extern Pool *D_0029C718;            // pool of the objects

struct Class_002BACF0 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C718) {
            D_0029C718 = func_0017E9B8(sizeof(Class_002BACF0));
        }
        return func_0013DA10(D_0029C718);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C718, object);
    }

    float *value;                  // 0x18

    Class_002BACF0(const char *name, float *address) : Class_002C0308(name), value(address) {
        format.word = SETTING_FLOAT;
    }
    Class_002BACF0(unsigned int hash, float *address) : Class_002C0308(hash), value(address) {
        format.word = SETTING_FLOAT;
    }

    virtual ~Class_002BACF0() {}
    virtual float GetFloat() {
        return *value;
    }
    virtual int GetInt() {
        if (format.Count()) {
            return ReadSettingBits(value, format);
        }
        return static_cast<int>(*value);
    }
    virtual void SetFloat(float number) {
        *value = number;
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<float *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        if (format.Count()) {
            int number = GetInt();
            stream->Transfer(&number, sizeof(number));
            SetInt(number);
        } else {
            stream->Transfer(value, sizeof(*value));
        }
    }
};

extern Pool *D_0029C714;            // pool of the objects

struct Class_002BAD68 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C714) {
            D_0029C714 = func_0017E9B8(sizeof(Class_002BAD68));
        }
        return func_0013DA10(D_0029C714);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C714, object);
    }

    unsigned int *value;           // 0x18

    Class_002BAD68(const char *name, unsigned int *address) : Class_002C0308(name), value(address) {
        format.word = SETTING_UNSIGNED_INT;
    }

    virtual ~Class_002BAD68() {}
    virtual float GetFloat() {
        return *value;
    }
    virtual int GetInt() {
        if (format.Count()) {
            return ReadSettingBits(value, format);
        }
        return *value;
    }
    virtual void SetFloat(float number) {
        *value = static_cast<unsigned int>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<unsigned int *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        if (format.Count()) {
            int number = GetInt();
            stream->Transfer(&number, sizeof(number));
            SetInt(number);
        } else {
            stream->Transfer(value, sizeof(*value));
        }
    }
};

extern Pool *D_0029C710;            // pool of the objects

struct Class_002BADE0 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C710) {
            D_0029C710 = func_0017E9B8(sizeof(Class_002BADE0));
        }
        return func_0013DA10(D_0029C710);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C710, object);
    }

    int *value;                    // 0x18

    Class_002BADE0(const char *name, int *address) : Class_002C0308(name), value(address) {
        format.word = SETTING_INT;
    }

    virtual ~Class_002BADE0() {}
    virtual float GetFloat() {
        return *value;
    }
    virtual int GetInt() {
        if (format.Count()) {
            return ReadSettingBits(value, format);
        }
        return *value;
    }
    virtual void SetFloat(float number) {
        *value = static_cast<int>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<int *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        if (format.Count()) {
            int number = GetInt();
            stream->Transfer(&number, sizeof(number));
            SetInt(number);
        } else {
            stream->Transfer(value, sizeof(*value));
        }
    }
};

extern Pool *D_0029C708;            // pool of the objects, those of Class_002C01A0 too

struct Class_002C0290 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C708) {
            D_0029C708 = func_0017E9B8(sizeof(Class_002C0290));
        }
        return func_0013DA10(D_0029C708);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C708, object);
    }

    unsigned short *value;         // 0x18

    Class_002C0290(const char *name, unsigned short *address)
        : Class_002C0308(name), value(address) {
        format.word = SETTING_UNSIGNED_SHORT;
    }

    virtual ~Class_002C0290() {}
    virtual float GetFloat() {
        return *value;
    }
    virtual int GetInt() {
        if (format.Count()) {
            return ReadSettingBits(value, format);
        }
        return *value;
    }
    virtual void SetFloat(float number) {
        *value = static_cast<unsigned short>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<unsigned short *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        if (format.Count()) {
            int number = GetInt();
            stream->Transfer(&number, sizeof(number));
            SetInt(number);
        } else {
            stream->Transfer(value, sizeof(*value));
        }
    }
};

// Float bits of 2 to the power (15 - 127), from the two exponent biases.
const unsigned int HALF_FLOAT_SCALE = 0x07800000;

inline float FloatFromBits(unsigned int bits) {
    float value;
    reinterpret_cast<unsigned int &>(value) = bits;
    return value;
}

inline unsigned int FloatBits(float value) {
    return reinterpret_cast<unsigned int &>(value);
}

// A float held in 16 bits: sign, five bits of exponent, ten of fraction.
struct Class_002C01A0 : Class_002C0290 {
    Class_002C01A0(const char *name, unsigned short *address) : Class_002C0290(name, address) {
        format.word = SETTING_FLOAT;
    }

    virtual float GetFloat() {
        unsigned int bits = *value;
        unsigned int word = (bits & 0x8000) << 16 | (bits & 0x7FFF) << 13;
        float scale = FloatFromBits(HALF_FLOAT_SCALE);
        return FloatFromBits(word) / scale;
    }
    virtual void SetFloat(float number) {
        float scale = FloatFromBits(HALF_FLOAT_SCALE);
        unsigned int bits = FloatBits(number * scale);
        *value = ((bits & 0x80000000) | (bits << 3)) >> 16;
    }
    // Takes the bits of a float.
    virtual void SetInt(int number) {
        SetFloat(FloatFromBits(number));
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        float number = GetFloat();
        stream->Transfer(&number, sizeof(number));
        SetFloat(number);
    }
};

extern "C" {
// These six return the entry they make for the value. The second takes the hash of
// the name, the third a float in 16 bits.
Class_002C0308 *func_0017DB30(const char *path, const char *name, float *value);
Class_002C0308 *func_0017DBD0(const char *path, unsigned int hash, float *value);
Class_002C0308 *func_0017DC70(const char *path, const char *name, unsigned short *value);
Class_002C0308 *func_0017DD10(const char *path, const char *name, unsigned int *value);
Class_002C0308 *func_0017DDB0(const char *path, const char *name, int *value);
Class_002C0308 *func_0017DE50(const char *path, const char *name, unsigned short *value);
// Callers pass a whole word. The entry reads and writes its low half as a signed short.
Class_002C0308 *func_0017E0A8(const char *path, const char *name, int *value);
// Does nothing.
void func_0017E528(const char *path);
// Find or create the group at this path and restore the previous group. Only the last
// part of the path is created.
SettingGroup *func_0017E6E0(const char *path);
// The same as func_0017D948 with the path first. Restores the previous group.
void func_0017E708(const char *path, Class_002C0458 *setting);
}

#endif
