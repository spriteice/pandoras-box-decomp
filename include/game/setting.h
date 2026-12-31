#ifndef GAME_SETTING_H
#define GAME_SETTING_H

#include "game/Class_002C03A8.h"
#include "game/assert.h"
#include "game/heap.h"
#include "game/instanceRegistry.h"
#include "game/libc.h"
#include "game/sharedPool.h"
#include "game/wadLists.h"

// Named values that can be changed while the game runs, in groups with a path.
// Probably a debug menu.
struct Class_002BD8E0;
struct Class_002C03D0;
struct WadEntry;

// Some of the kinds stored in the flags of Class_002C0458. Kind 6, made by func_0017FC68,
// is a group too. How it differs from kind 3 is unknown.
const int SETTING_KIND_CALLBACK = 1;
const int SETTING_KIND_GROUP = 3;
const int SETTING_KIND_VALUE = 4;
const int SETTING_KIND_INSTANCE_GROUP = 5;

// Codes for the type of a setting's value.
const unsigned int SETTING_FLOAT = 0;
const unsigned int SETTING_INT = 1;
const unsigned int SETTING_UNSIGNED_INT = 2;
const unsigned int SETTING_SHORT = 3;
const unsigned int SETTING_UNSIGNED_SHORT = 4;
const unsigned int SETTING_SIGNED_CHAR = 5;
const unsigned int SETTING_UNSIGNED_CHAR = 6;
const unsigned int SETTING_NAMED = 7;
const unsigned int SETTING_STRING = 10;

// The fields of Class_002C0458, without its virtual functions. As a member of the class
// itself, the empty operator delete would be written out, and the original holds no copy
// that could be told from its other empty functions.
struct SettingFields {
    // Neither the destructor of Class_002C0458 nor that of Class_002C0308 acts on the
    // delete flag.
    void operator delete(void *) {}

    unsigned int nameHash;         // 0x0  SetName stores 0xFFFFFFFF for a null name
    Class_002C03D0 *group;         // 0x4  the group that holds it, or null
    unsigned int flags;            // 0x8  constructors set bit 0 and put the kind in bits 1 to 4
};

// Settings, their groups and entries that call a function share this base.
struct Class_002C0458 : SettingFields {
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
    // Index in D_0029C680. Zero skips the callback after loading the value.
    unsigned int callback : 5;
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
// The constructors of the base call these. They store the kind and set the hash through
// slot 2 or 3.
void func_00180A90(Class_002C0458 *entry, const char *name, int kind);
void func_00180AE8(Class_002C0458 *entry, unsigned int hash, int kind);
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

// Save a string with its terminating zero, or load one into a buffer of the given size.
// The string setting uses it, and the loader for paths and names of groups.
inline void TransferSettingText(Class_002C03A8 *stream, char *text, unsigned int size) {
    if (stream->saving) {
        unsigned int bytes = strlen(text) + 1;
        stream->Transfer(text, bytes);
    } else {
        for (unsigned int i = 0; i < size; i++) {
            unsigned char character;
            stream->Transfer(&character, sizeof(character));
            text[i] = character;
            if (!character) {
                break;
            }
        }
        text[size - 1] = 0;
    }
}

typedef void (*SettingLoadCallback)(Class_002C0308 *setting);
extern unsigned char D_0029C678;    // next free index, starts at 1
// Load callbacks for individual settings. The create command holds its own callback.
extern SettingLoadCallback D_0029C680[32];

// Settings share a slot for each distinct callback. A new slot uses the index
// read back from the five-bit field, with no check for a full table.
inline void SetLoadCallback(Class_002C0308 *setting, SettingLoadCallback callback) {
    for (int i = 0; i < D_0029C678; i++) {
        if (callback == D_0029C680[i]) {
            setting->format.bits.callback = i;
            return;
        }
    }
    setting->format.bits.callback = D_0029C678;
    D_0029C680[setting->format.bits.callback] = callback;
    D_0029C678++;
}

// The settings for one number. The next seven classes share the same virtual methods
// apart from the number's type and the pool. Each has its own type code. The original
// probably has a template here.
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
    Class_002BAD68(unsigned int hash, unsigned int *address) : Class_002C0308(hash), value(address) {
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
    Class_002BADE0(unsigned int hash, int *address) : Class_002C0308(hash), value(address) {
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

extern Pool *D_0029C70C;            // pool of the objects

struct Class_002BAE58 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C70C) {
            D_0029C70C = func_0017E9B8(sizeof(Class_002BAE58));
        }
        return func_0013DA10(D_0029C70C);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C70C, object);
    }

    short *value;                  // 0x18

    Class_002BAE58(const char *name, short *address) : Class_002C0308(name), value(address) {
        format.word = SETTING_SHORT;
    }
    Class_002BAE58(unsigned int hash, short *address) : Class_002C0308(hash), value(address) {
        format.word = SETTING_SHORT;
    }

    virtual ~Class_002BAE58() {}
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
        *value = static_cast<short>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<short *>(address);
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

extern Pool *D_0029C704;            // pool of the objects

struct Class_002BAED0 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C704) {
            D_0029C704 = func_0017E9B8(sizeof(Class_002BAED0));
        }
        return func_0013DA10(D_0029C704);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C704, object);
    }

    signed char *value;            // 0x18

    Class_002BAED0(unsigned int hash, signed char *address) : Class_002C0308(hash), value(address) {
        format.word = SETTING_SIGNED_CHAR;
    }

    virtual ~Class_002BAED0() {}
    virtual float GetFloat();
    virtual int GetInt() {
        if (format.Count()) {
            return ReadSettingBits(value, format);
        }
        return *value;
    }
    virtual void SetFloat(float number) {
        *value = static_cast<signed char>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<signed char *>(address);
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

extern Pool *D_0029C700;            // pool of the objects

struct Class_002BAF48 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C700) {
            D_0029C700 = func_0017E9B8(sizeof(Class_002BAF48));
        }
        return func_0013DA10(D_0029C700);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C700, object);
    }

    unsigned char *value;          // 0x18

    Class_002BAF48(const char *name, unsigned char *address) : Class_002C0308(name), value(address) {
        format.word = SETTING_UNSIGNED_CHAR;
    }
    Class_002BAF48(unsigned int hash, unsigned char *address) : Class_002C0308(hash), value(address) {
        format.word = SETTING_UNSIGNED_CHAR;
    }

    virtual ~Class_002BAF48() {}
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
        *value = static_cast<unsigned char>(number);
    }
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<unsigned char *>(address);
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
    Class_002C0290(unsigned int hash, unsigned short *address)
        : Class_002C0308(hash), value(address) {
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
    Class_002C01A0(unsigned int hash, unsigned short *address) : Class_002C0290(hash, address) {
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

// Holds the number that stands for 1 in Class_002C0218. Only a constant read from a
// structure gives SetFloat's code, a plain one is shorter.
struct FractionScale {
    float maximum;
};

// A number from 0 to 1 held in 16 bits.
struct Class_002C0218 : Class_002C0290 {
    Class_002C0218(unsigned int hash, unsigned short *address) : Class_002C0290(hash, address) {
        format.word = SETTING_FLOAT;
    }

    virtual float GetFloat();
    virtual void SetFloat(float number) {
        const FractionScale scale = { 65535.0f };
        *value = static_cast<unsigned short>(number * scale.maximum);
    }
    virtual void SetInt(int number) {
        SetFloat(FloatFromBits(number));
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        float number = GetFloat();
        stream->Transfer(&number, sizeof(number));
        SetFloat(number);
    }
};

// A setting for one or more bits of a word, read and set as 0 or 1.
extern Pool *D_0029C724;            // pool of the objects

struct Class_002C0128 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C724) {
            D_0029C724 = func_0017E9B8(sizeof(Class_002C0128));
        }
        return func_0013DA10(D_0029C724);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C724, object);
    }

    unsigned int *value;           // 0x18
    unsigned int mask;             // 0x1C

    Class_002C0128(unsigned int hash, unsigned int *address, unsigned int mask);

    virtual ~Class_002C0128() {}
    virtual int GetInt() {
        unsigned int word;
        const unsigned char *bytes = reinterpret_cast<const unsigned char *>(value);
        reinterpret_cast<SettingBytes &>(word).bytes[0] = bytes[0];
        reinterpret_cast<SettingBytes &>(word).bytes[1] = bytes[1];
        reinterpret_cast<SettingBytes &>(word).bytes[2] = bytes[2];
        reinterpret_cast<SettingBytes &>(word).bytes[3] = bytes[3];
        return (word & mask) != 0;
    }
    virtual void SetInt(int number) {
        unsigned int word;
        const unsigned char *bytes = reinterpret_cast<const unsigned char *>(value);
        reinterpret_cast<SettingBytes &>(word).bytes[0] = bytes[0];
        reinterpret_cast<SettingBytes &>(word).bytes[1] = bytes[1];
        reinterpret_cast<SettingBytes &>(word).bytes[2] = bytes[2];
        reinterpret_cast<SettingBytes &>(word).bytes[3] = bytes[3];
        if (number) {
            word |= mask;
        } else {
            word &= ~mask;
        }
        reinterpret_cast<SettingBytes *>(value)->bytes[0] = reinterpret_cast<SettingBytes &>(word).bytes[0];
        reinterpret_cast<SettingBytes *>(value)->bytes[1] = reinterpret_cast<SettingBytes &>(word).bytes[1];
        reinterpret_cast<SettingBytes *>(value)->bytes[2] = reinterpret_cast<SettingBytes &>(word).bytes[2];
        reinterpret_cast<SettingBytes *>(value)->bytes[3] = reinterpret_cast<SettingBytes &>(word).bytes[3];
    }
    virtual void SetValue(void *address) {
        value = static_cast<unsigned int *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        unsigned char number = GetInt();
        stream->Transfer(&number, sizeof(number));
        SetInt(number);
    }
};

// A setting for a string in a buffer, or for the hash of a string.
extern Pool *D_0029C728;            // pool of the objects

struct Class_002C00B0 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C728) {
            D_0029C728 = func_0017E9B8(sizeof(Class_002C00B0));
        }
        return func_0013DA10(D_0029C728);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C728, object);
    }

    char *value;                   // 0x18  the text, or an unsigned int with its hash
    // The word at 0x1C.
    int length : 31;               // size of the buffer
    unsigned int hashed : 1;       // store a hash instead of the text

    Class_002C00B0(const char *name, char *address, int size, bool hash);
    Class_002C00B0(unsigned int nameHash, char *address, int size, bool hash);

    virtual ~Class_002C00B0() {}
    virtual const char *GetString() {
        return value;
    }
    virtual void SetValue(void *address) {
        value = static_cast<char *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int);
};

// Settings for a short or a signed char with a name for each value. Neither keeps
// the names. The virtual methods differ only in the value type and pool, so the
// original probably has a template here.
extern Pool *D_0029C71C;            // pool of the objects

struct Class_002BAC78 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C71C) {
            D_0029C71C = func_0017E9B8(sizeof(Class_002BAC78));
        }
        return func_0013DA10(D_0029C71C);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C71C, object);
    }

    short *value;                  // 0x18

    Class_002BAC78(const char *name, short *address, const char **names, int);
    Class_002BAC78(unsigned int hash, short *address, const char **names, int);

    // Reading a bit field reads four bytes from the address of the short.
    short Get() const {
        if (format.Count()) {
            return func_0017DA78(value, format.Shift(), format.Count(), format.Offset());
        }
        return *value;
    }
    void Set(short number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }

    virtual ~Class_002BAC78() {}
    virtual int GetInt() {
        return Get();
    }
    // SetInt passes the address of the int. Transfer passes a copy of the short.
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<short *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        short number = Get();
        stream->Transfer(&number, sizeof(number));
        Set(number);
    }
};

extern Pool *D_0029C720;            // pool of the objects

struct Class_002BAC00 : Class_002C0308 {
    void *operator new(unsigned int) {
        if (!D_0029C720) {
            D_0029C720 = func_0017E9B8(sizeof(Class_002BAC00));
        }
        return func_0013DA10(D_0029C720);
    }
    // The padding after the pool free in the destructor shows the assert.
    void operator delete(void *object) {
        GAME_ASSERT();
        func_0013DB18(D_0029C720, object);
    }

    signed char *value;            // 0x18

    Class_002BAC00(unsigned int hash, signed char *address, const char **names, int);

    // Reading a bit field reads four bytes from the address of the signed char.
    signed char Get() const {
        if (format.Count()) {
            return func_0017DA78(value, format.Shift(), format.Count(), format.Offset());
        }
        return *value;
    }
    void Set(signed char number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }

    virtual ~Class_002BAC00() {}
    virtual int GetInt() {
        return Get();
    }
    // SetInt passes the address of the int. Transfer passes a copy of the signed char.
    virtual void SetInt(int number) {
        if (format.Count()) {
            func_0017D970(&number, value, format.Shift(), format.Count(), format.Offset());
        } else {
            *value = number;
        }
    }
    virtual void SetValue(void *address) {
        value = static_cast<signed char *>(address);
    }
    virtual void Transfer(Class_002C03A8 *stream, int) {
        signed char number = Get();
        stream->Transfer(&number, sizeof(number));
        Set(number);
    }
};

// Pools for the arrays of entries, one for each capacity.
extern Pool *D_0029C79C;            // 4 entries
extern Pool *D_0029C7A0;            // 8
extern Pool *D_0029C7A4;            // 16
extern Pool *D_0029C7A8;            // 32
extern Pool *D_0029C7AC;            // 64
extern Pool *D_0029C7B0;            // 128
extern Pool *D_0029C7B4;            // 270
extern Pool *D_0029C7B8;            // 650

extern "C" {
// Give the array of entries back to its pool. The fields keep their values.
void func_0017F260(Class_002C03D0 *group);
// Delete all entries, the last one first.
void func_0017FB50(Class_002C03D0 *group);
// Return the index of an entry, or -1.
int func_00180928(Class_002C03D0 *group, Class_002C0458 *entry);
}

// A group of settings and other groups.
struct Class_002C03D0 : Class_002C0458 {
    void *operator new(unsigned int) {
        return func_0013DA10(func_0017E958());
    }

    WadLists *lists;               // 0x10  the lists that hold the group, may be null
    Class_002C0458 **entries;      // 0x14
    unsigned int groupFlags;       // 0x18  bit 0 marks changes here and in all parents
    short unk1C;                   // 0x1C  starts at -1
    short selected;                // 0x1E  index of an entry, or -1
    unsigned short count;          // 0x20
    unsigned short capacity;       // 0x22

    Class_002C03D0(const char *name, Class_002C03D0 *parent, int kind)
        : Class_002C0458(name, kind) {
        entries = 0;
        count = 0;
        capacity = 0;
        group = parent;
        selected = -1;
        unk1C = -1;
        groupFlags = 0;
        lists = D_0029C74C;
        if (lists) {
            func_0017ECE0(lists, this);
        }
    }

    virtual ~Class_002C03D0() {
        func_0017FB50(this);
        func_0017F260(this);
        if (lists) {
            func_0017ED28(lists, this);
        }
    }
    // The destructor above calls this out of line, which shows that it comes later.
    void operator delete(void *object) {
        func_0013DB18(func_0017E958(), object);
    }

    void MarkChanged() {
        groupFlags |= 1;
        if (group) {
            group->MarkChanged();
        }
    }

    // Remove an entry and delete it, by index or by address. A negative index does
    // nothing. The second returns the index, or -1 if the group does not hold the entry.
    virtual void Slot4(short index);
    virtual short Slot5(Class_002C0458 *entry);
    // Called on entering the group. Empty in this class.
    virtual void Slot6() {}
    virtual Class_002C0458 *Slot7(int index) {
        return entries[index];
    }
    virtual short Slot8() {
        return count;
    }
    // Take an entry out. The second leaves the flags alone.
    virtual void Slot9(int index);
    virtual void Slot10(int index);
};

typedef void (*SettingCallback)(void *, void *, void *);

// Both destructors free to the same pool. The inner one calls ~Class_002C0458.
// Which callback fields belong to this inferred base is unknown.
struct PooledCallback : Class_002C0458 {
    void *operator new(unsigned int) {
        return func_0013DA10(func_0017E998());
    }
    void operator delete(void *object) {
        func_0013DB18(func_0017E998(), object);
    }

    SettingCallback callback;      // 0x10
    void *arg1;                    // 0x14
    void *arg2;                    // 0x18
    void *arg3;                    // 0x1C

    PooledCallback(const char *name, SettingCallback callback, void *arg1, void *arg2, void *arg3)
        : Class_002C0458(name, SETTING_KIND_CALLBACK), callback(callback),
          arg1(arg1), arg2(arg2), arg3(arg3) {}
};

// An entry that calls a function with three saved arguments.
struct Class_002C0430 : PooledCallback {
    // Inline in the registry constructor. Its assembly build needs the
    // out-of-line definition to emit this table and implicit destructor.
#ifdef NONMATCHING
    inline
#endif
    Class_002C0430(const char *name, SettingCallback callback,
                   void *arg1, void *arg2, void *arg3);
};

// The settings group for one type of instance under /TweakTemplates.
struct Class_002BEB60 : Class_002C03D0 {
    void *operator new(unsigned int) {
        return func_0013DA10(func_0017E978());
    }
    void operator delete(void *object) {
        func_0013DB18(func_0017E978(), object);
    }

    Class_002C0430 *create;         // 0x24  Create Instance
    Class_002BEA98 *registry;       // 0x28  null in groups made by func_0018C168
    Class_002C0290 *number;         // 0x2C  InstanceRefNum
    unsigned int index;             // 0x30  loop index in func_0018C168

    // Inline in the registry constructor. Its assembly build needs the
    // out-of-line definition to emit this table and implicit destructor.
#ifdef NONMATCHING
    inline
#endif
    Class_002BEB60(const char *name, Class_002C03D0 *parent);
};

// Lies in front of an instance group. Operator new, which only derived groups use,
// stores the size of the whole block, this header included.
struct InstanceGroupHeader {
    unsigned int size;
};

// A group for one instance. Its entries are the settings of the registry, which all
// instances share, and then its own. On entry it binds the shared ones to that instance.
struct Class_002BEAF8 : Class_002C03D0 {
    Class_002BEBC0 *registry;       // 0x24
    Class_002BEAD8 *instance;       // 0x28

    // Inlined in derived groups. The parameter order is inferred.
    Class_002BEAF8(const char *name, Class_002C03D0 *parent, Class_002BEBC0 *registry);
    virtual ~Class_002BEAF8() {
        registry->Slot3(this);
    }
    // Slots 4, 5 and 9 leave the shared settings alone.
    virtual void Slot4(short index);
    virtual short Slot5(Class_002C0458 *entry);
    virtual void Slot6() {
        func_001811E0(registry, this, instance);
    }
    virtual Class_002C0458 *Slot7(int index);
    virtual short Slot8() {
        return registry->SettingCount() + Class_002C03D0::Slot8();
    }
    virtual void Slot9(int index);
    virtual void Slot11() = 0;

    // The load callback of a setting while it is bound to an instance. The setting's group
    // is always that instance's.
    static void OnSettingLoaded(Class_002C0308 *setting) {
        static_cast<Class_002BEAF8 *>(setting->group)->Slot11();
    }

    // The destructor calls this out of line, which shows that it comes later.
    void operator delete(void *object) {
        InstanceGroupHeader *afterHeader = static_cast<InstanceGroupHeader *>(object);
        func_0013DB18(func_0017E9B8(afterHeader[-1].size), afterHeader - 1);
    }
};

// A type 0x71 payload kept for a later load. The size excludes the added zero byte.
struct SettingBlock {
    int size;                      // 0x0  bytes that follow
    char data[1];                  // 0x4
};

// Type 0x72. A path names the instance. Its data follows the path's terminating zero.
struct SettingInstancePayload {
    unsigned int unk0;             // 0x0  passed to func_0017FF00 but ignored
    char path[1];                  // 0x4
};

// A place in the tree of groups that a path starts from.
struct SettingCursor {
    Class_002C0458 *entry;         // 0x0  selected entry, first entry or null
    Class_002C03D0 *group;         // 0x4
    Class_002C03D0 *root;          // 0x8  starting group for absolute paths

    SettingCursor() {
        entry = 0;
        group = 0;
        root = 0;
    }
};

extern const char *D_0029BD38;      // "/Debug"
extern Class_002C03D0 *D_0029C740;  // root of all groups
extern SettingCursor *D_0029C744;   // current cursor
extern Class_002C0430 *D_0029C748;  // entry during the callback
extern int D_0029C73C;              // set while a wad entry's settings load
extern const char *settingBoolNames[3];

extern "C" {
// These return the entry they make for the value. The second takes the hash of the name,
// the third a float in 16 bits.
Class_002C0308 *func_0017DB30(const char *path, const char *name, float *value);
Class_002C0308 *func_0017DBD0(const char *path, unsigned int hash, float *value);
Class_002C0308 *func_0017DC70(const char *path, const char *name, unsigned short *value);
Class_002C0308 *func_0017DD10(const char *path, const char *name, unsigned int *value);
Class_002C0308 *func_0017DDB0(const char *path, const char *name, int *value);
Class_002C0308 *func_0017DE50(const char *path, const char *name, unsigned short *value);
Class_002C0308 *func_0017DEF0(const char *path, const char *name, short *value);
Class_002C0308 *func_0017DF90(const char *path, const char *name, unsigned char *value);
// The names "FALSE" and "TRUE" go to the constructor. The setting uses the low
// half of the word as a signed short.
Class_002C0308 *func_0017E0A8(const char *path, const char *name, int *value);
// The text in a buffer of the given size.
Class_002C0308 *func_0017E0D8(const char *path, const char *name, char *value, int size);
// The value is the address of a 32-bit hash. The size limits the text it is made from.
Class_002C0308 *func_0017E170(const char *path, const char *name, unsigned int *value, int size);
// All three callers pass zero last. The constructor ignores the names and the last argument.
Class_002C0308 *func_0017E478(const char *path, const char *name, short *value,
                              const char **names, int);
// Does nothing.
void func_0017E528(const char *path);
// Make the heap for the settings and the shared pools, then the root of all groups.
void func_0017E530(void);
// Make the group at this path the one in use.
void func_0017E690(const char *path);
// Both look up the last part of the path and restore the previous group.
// Only a missing last part is created, with kind 3 or 6 respectively.
void func_0017E6B8(const char *path);
// Return the group found or created.
Class_002C03D0 *func_0017E6E0(const char *path);
// The same as func_0017D948 with the path first. Restores the previous group.
void func_0017E708(const char *path, Class_002C0458 *setting);
// Does nothing. Called with every flip.
void func_0017E770(void);
// Find an entry by its path. Null if there is none.
Class_002C0458 *func_0017E778(const char *path);
// Load the saved block named "TWK_" plus the name up to its first dot, starting
// at path. Free the block even if the version is too old. Return -1 if absent,
// otherwise the loader's result. Both callers pass 1 last. It is unused.
int func_0017E7A0(const char *name, const char *path, int minVersion, int);

// Wad entries with settings, types 0x72 and 0x71.
void func_0017EAD0(WadEntry *entry, const void *payload);
void func_0017EB40(WadEntry *entry, const void *payload);

// Make the pools for the arrays of entries.
void func_0017F1C8(void);
// Add an entry at the end. A full array moves to the next larger size, up to 650 entries.
void func_0017F448(Class_002C03D0 *group, Class_002C0458 *setting);

// Make and append a child group of kind 3 or 6.
Class_002C03D0 *func_0017FBC0(Class_002C03D0 *parent, const char *name);
Class_002C03D0 *func_0017FC68(Class_002C03D0 *parent, const char *name);
// Search from start, wrapping once. ".." gives the parent.
Class_002C0458 *func_0017FD10(Class_002C03D0 *group, const char *name, short start, short *index);
void func_001809D0(Class_002C0430 *entry);

// A cursor is in one group and has its own root.
Class_002C03D0 *func_00180BC8(SettingCursor *cursor, const char *path);
Class_002C03D0 *func_00180C50(SettingCursor *cursor, const char *path);
void func_00180CD8(SettingCursor *cursor, Class_002C03D0 *root);
void func_00180D08(SettingCursor *cursor, Class_002C03D0 *group);
void func_00180DF0(SettingCursor *cursor, const char *path);
// Copy one part and return the text after the slash, or null at the end.
const char *func_00180E10(char *dest, const char *src);
void func_00180E50(SettingCursor *cursor, const char *name);
// Stop at an empty part or the last part and return its start in the path.
const char *func_00180E90(SettingCursor *cursor, const char *path, int enterLast);
// Look up a path without moving the cursor.
Class_002C0458 *func_00180F58(SettingCursor *cursor, const char *path, Class_002C03D0 *group,
                              short start, short *index);
// Enter the parent along the path and look up the last part there.
Class_002C0458 *func_00181020(SettingCursor *cursor, const char *path);
// Set up /System, /Debug and the sound and flash settings outside any wad.
void func_00181068(void);
// Test for an instance, retain it for the current wad or save a copy of its data.
bool func_001810B8(Class_002BEB60 *group, unsigned short number);
void func_001810E0(Class_002BEB60 *group, unsigned short number);
void func_00181130(Class_002BEB60 *group, unsigned short number, const void *data, unsigned int size);
// Load settings at the cursor. A missing path component that cannot be created
// gives -1. An existing instance on the path ends the load with the file version,
// as does reaching the end of the file. If the version is below a nonnegative
// minimum, return the minimum without loading any records. The name is unused.
int func_00180090(Class_002BD8E0 *file, SettingCursor *cursor, const char *name, int minVersion);
// Return 1 at the end of the path or 0 after retaining an existing instance.
// The second argument is unused.
int func_0017FF00(const char *path, unsigned int, const void *data, unsigned int size);
}

#endif
