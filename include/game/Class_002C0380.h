#ifndef GAME_CLASS_002C0380_H
#define GAME_CLASS_002C0380_H

#include "game/Class_002C03A8.h"
#include "game/file.h"

// The high half of a tag selects the record. The low half of a value tag gives its size code.
const unsigned char SETTING_ENTER_TAG = 0x10;
const unsigned char SETTING_VALUE_TAG = 0x20;
const unsigned char SETTING_LEAVE_TAG = 0x40;
const unsigned char SETTING_PATH_TAG = 0x80;
const int SETTING_FILE_BUFFER_SIZE = 0x1000;
const int SETTING_FILE_HALF_SIZE = SETTING_FILE_BUFFER_SIZE / 2;
// Starts a file that has a version in its second word. Others count as version 0.
const unsigned int SETTING_FILE_MAGIC = 0xFEDCBA98;

struct SettingFileHeader {
    unsigned int magic;             // 0x0
    int version;                    // 0x4
};

extern bool D_0029C790;             // set while a stream uses the buffer
extern char D_00303638[SETTING_FILE_BUFFER_SIZE];

// A stream that loads settings from a file through the one buffer.
struct Class_002C0380 : Class_002C03A8 {
    int version;                    // 0x8
    int position;                   // 0xC   next byte in the buffer
    int available;                  // 0x10  bytes in the buffer
    Class_002BD8E0 *file;           // 0x14
    char *buffer;                   // 0x18

    Class_002C0380(Class_002BD8E0 *file);
    virtual ~Class_002C0380() {
        D_0029C790 = false;
    }
    virtual void Transfer(void *data, unsigned int size);
    virtual unsigned char PeekByte();

    // Whether everything is used up. Only the end of the file leaves the buffer under half full.
    bool AtEnd();
    // Once the first half is used up, move the second half down and read more.
    void Refill();
};

#endif
