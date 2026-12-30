#include "game/setting.h"
#include "game/libc.h"

void func_0017D948(Class_002C0458 *setting, const char *path) {
    func_0017E708(path, setting);
}

void func_0017D970(const void *source, void *target, int shift, unsigned int count, int offset) {
    unsigned int mask = 0;
    unsigned int value;
    memcpy(&value, source, sizeof(value));
    while (count--) {
        mask = mask << 1 | 1;
    }
    value = (value + offset) << shift;
    mask <<= shift;

    unsigned int word;
    unsigned char *bytes = static_cast<unsigned char *>(target);
    reinterpret_cast<SettingBytes &>(word).bytes[0] = bytes[0];
    reinterpret_cast<SettingBytes &>(word).bytes[1] = bytes[1];
    reinterpret_cast<SettingBytes &>(word).bytes[2] = bytes[2];
    reinterpret_cast<SettingBytes &>(word).bytes[3] = bytes[3];
    word = (mask & value) | (word & ~mask);
    bytes[0] = reinterpret_cast<SettingBytes &>(word).bytes[0];
    bytes[1] = reinterpret_cast<SettingBytes &>(word).bytes[1];
    bytes[2] = reinterpret_cast<SettingBytes &>(word).bytes[2];
    bytes[3] = reinterpret_cast<SettingBytes &>(word).bytes[3];
}

int func_0017DA78(const void *source, int shift, unsigned int count, int offset) {
    unsigned int mask = 0;
    unsigned int value;
    memcpy(&value, source, sizeof(value));
    while (count--) {
        mask = mask << 1 | 1;
    }
    mask <<= shift;
    value = (value & mask) >> shift;
    return value - offset;
}

void Class_002C0308::Slot4() {
}

Class_002C0308 *func_0017DB30(const char *path, const char *name, float *value) {
    Class_002BACF0 *setting = new Class_002BACF0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DBD0(const char *path, unsigned int hash, float *value) {
    Class_002BACF0 *setting = new Class_002BACF0(hash, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DC70(const char *path, const char *name, unsigned short *value) {
    Class_002C01A0 *setting = new Class_002C01A0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DD10(const char *path, const char *name, unsigned int *value) {
    Class_002BAD68 *setting = new Class_002BAD68(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DDB0(const char *path, const char *name, int *value) {
    Class_002BADE0 *setting = new Class_002BADE0(name, value);
    func_0017D948(setting, path);
    return setting;
}

Class_002C0308 *func_0017DE50(const char *path, const char *name, unsigned short *value) {
    Class_002C0290 *setting = new Class_002C0290(name, value);
    func_0017D948(setting, path);
    return setting;
}
