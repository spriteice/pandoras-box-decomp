#ifndef GAME_FILE_H
#define GAME_FILE_H

#include "game/assert.h"
#include "game/libc.h"

const int FILE_PATH_CAPACITY = 0x200;
const int FILE_HANDLE_COUNT = 32;

// Flags of an open file.
const unsigned int FILE_SYNC = 0x200;
const unsigned int FILE_READ_PENDING = 0x4000;

// Handles that are not open. A failed open leaves the driver's negative result.
const int FILE_CLOSED = -1;
const int FILE_OPEN_PENDING = -2;

// The third argument passed by main supplies the prefix when argc is zero.
struct FileBootArgs {
    int unk0;                       // 0x0
    const char *path;               // 0x4
};

// What the I/O processor needs to open a file. 0xED fills the unused bytes.
struct FileOpenRequest {
    char name[16];                  // 0x0
    unsigned int flags;             // 0x10
    int unk14;                      // 0x14
    int sync;                       // 0x18

    FileOpenRequest(const char *path, unsigned int openFlags) {
        func_0028943C(this, 0xED, sizeof(*this));
        strcpy(name, path);
        flags = openFlags;
        unk14 = 0;
    }
};

// One file's entry in the status block. `status` is 0 once a read has finished.
struct FileStatus {
    int size;                       // 0x0
    int status;                     // 0x4
    char pad8[0x18];                // 0x8
    char name[16];                  // 0x20
};

// A slot for a file the driver has loaded. Unloading the file clears unk0.
struct DriverFileStatus {
    int unk0;                       // 0x0
    int unk4;                       // 0x4
};

// A slot for a bank the driver has loaded.
struct DriverBankStatus {
    char pad0[0x1C];                // 0x0
    unsigned int value;             // 0x1C  low 12 bits checked against the sound id
};

// Status block that the I/O processor writes, 0x280 bytes. The space before
// other data at 0x24C suggests six file entries. In the same way there is space for
// five driver files and eight banks. The four-bit slot index alone gives no count.
struct IopStatus {
    char pad0[4];                   // 0x0
    DriverFileStatus driverFiles[5]; // 0x4
    DriverBankStatus banks[8];      // 0x2C
    FileStatus files[6];            // 0x12C
    char pad24C[0x24];              // 0x24C
    int unk270;                     // 0x270
    int unk274;                     // 0x274
    int unk278;                     // 0x278  2 ends a movie
    char pad27C[4];                 // 0x27C
};

extern IopStatus *D_0029BE50;
// Where files come from: 0 disc, 1 host, 2 the prefix in D_00304C68.
extern int D_0029C4E4;
// All -1 at first. Only func_0017B0C8 uses it.
extern int D_0029C4F0[FILE_HANDLE_COUNT];
extern char D_00304A68[FILE_PATH_CAPACITY];
extern char D_00304C68[0x80];

// A file that the sound driver opens and reads on the I/O processor. The
// compiler puts the vptr at 0x10, after the four words.
struct Class_002BD8E0 {
    int handle;                     // 0x0
    unsigned int flags;             // 0x4
    int size;                       // 0x8  -1 after a failed open, -2 while pending
    int position;                   // 0xC

    Class_002BD8E0();
    virtual ~Class_002BD8E0();
    virtual void Close();
    // Every caller passes a third argument, and neither version reads it.
    virtual unsigned int Read(void *dst, unsigned int count, int);
    virtual bool Done();

    bool Open(const char *name, unsigned int openFlags);
    const char *Name();
};

// A file in memory. The implicit destructor just calls the base's.
struct Class_002BD8A8 : Class_002BD8E0 {
    int left;                       // 0x14  bytes after `data`
    char *data;                     // 0x18

    Class_002BD8A8(char *start, int size) {
        data = start;
        left = size;
    }
    virtual unsigned int Read(void *dst, unsigned int count, int);
    virtual bool Done();
    virtual int Write(const char *src, int count);
};

extern "C" {
int func_0017AA78(void);
int func_0017AA88(int argc, char **argv, FileBootArgs *args);
char *func_0017AB28(const char *path, char *out, int mode);
char *func_0017AC88(const char *path);
void func_0017ACB8(void);
void func_0017AD30(int handle, long user);
void func_0017AFC0(int result, long user);
void func_0017B0C8(int handle);
}

#endif
