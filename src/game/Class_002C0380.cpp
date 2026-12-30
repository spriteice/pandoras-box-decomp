#include "game/Class_002C0380.h"
#include "game/libc.h"

// The buffer has one user at a time. Its address is formed before the test, which shows
// an argument.
static inline char *ClaimBuffer(char *storage) {
    if (D_0029C790) {
        func_0028A0C8("Used!\n");
        exit(-1);
    }
    D_0029C790 = true;
    return storage;
}

Class_002C0380::Class_002C0380(Class_002BD8E0 *source) : Class_002C03A8(0) {
    buffer = ClaimBuffer(D_00303638);
    file = source;
    position = 0;
    available = file->Read(buffer, SETTING_FILE_BUFFER_SIZE, SETTING_FILE_BUFFER_SIZE);
    SettingFileHeader *header = reinterpret_cast<SettingFileHeader *>(buffer);
    if (header->magic == SETTING_FILE_MAGIC) {
        version = header->version;
        position += sizeof(SettingFileHeader);
    } else {
        version = 0;
    }
}

bool Class_002C0380::AtEnd() {
    return position >= available && available < SETTING_FILE_HALF_SIZE;
}

void Class_002C0380::Refill() {
    if (position > SETTING_FILE_HALF_SIZE) {
        memcpy(buffer, buffer + SETTING_FILE_HALF_SIZE, SETTING_FILE_HALF_SIZE);
        position -= SETTING_FILE_HALF_SIZE;
        available += file->Read(buffer + SETTING_FILE_HALF_SIZE, SETTING_FILE_HALF_SIZE,
                                SETTING_FILE_HALF_SIZE) - SETTING_FILE_HALF_SIZE;
    }
}

void Class_002C0380::Transfer(void *data, unsigned int size) {
    memcpy(data, buffer + position, size);
    position += size;
    Refill();
}

unsigned char Class_002C0380::PeekByte() {
    return buffer[position];
}
