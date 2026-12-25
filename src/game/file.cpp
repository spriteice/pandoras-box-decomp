#include "game/file.h"
#include "game/libkernl.h"
#include "game/snd.h"

const int PATH_COPY = -2;
const int PATH_CURRENT = -1;
const int PATH_DISC = 0;
const int PATH_HOST = 1;
const int PATH_PREFIX = 2;

const unsigned int SMPD = 0x534D5044;
const int SMPD_READ = 6;
const int SMPD_CLOSE = 7;
const int SMPD_OPEN = 15;

// Return the current path mode.
int func_0017AA78(void) {
    return D_0029C4E4;
}

// Select the device from the boot path. With no arguments, keep the supplied
// prefix through the first comma, including the comma itself.
int func_0017AA88(int argc, char **argv, FileBootArgs *args) {
    D_00304C68[0] = 0;
    if (argc) {
        if (!strncmp(argv[0], "cdrom", 5)) {
            D_0029C4E4 = PATH_DISC;
        } else {
            D_0029C4E4 = PATH_HOST;
        }
    } else {
        D_0029C4E4 = PATH_PREFIX;
        func_00289D38(D_00304C68, args->path, sizeof(D_00304C68) - 1);
        D_00304C68[sizeof(D_00304C68) - 1] = 0;
        char *comma = func_00289624(D_00304C68, ',');
        if (comma) {
            comma[1] = 0;
        }
    }
    return D_0029C4E4;
}

// Build a device path, leaving explicit host paths alone. The label after
// the switch is padded, as in func_0016D148.
char *func_0017AB28(const char *path, char *out, int mode) {
    if (mode == PATH_CURRENT) {
        mode = D_0029C4E4;
    }
    if (!out) {
        out = D_00304A68;
    }
    if (!func_0028D2F0(path, "host0:", 6)) {
        func_00289910(out, path);
        return out;
    }
    switch (mode) {
    case PATH_COPY:
        func_00289910(out, path);
        break;
    case PATH_DISC: {
        char disc[FILE_PATH_CAPACITY];
        func_00289910(disc, path);
        func_0028D4D0(disc);
        for (char *p = disc; *p; p++) {
            if (*p == '/') {
                *p = '\\';
            }
        }
        func_0028A2B0(out, "cdrom0:\\%s;1", disc);
        break;
    }
    case PATH_HOST:
        func_0028A2B0(out, "host0:%s", path);
        break;
    case PATH_PREFIX:
        func_0028A2B0(out, "%s%s", D_00304C68, path);
        break;
    default:
        GAME_ASSERT();
        break;
    }
    return out;
}

// Format a path in the shared buffer using the current device.
char *func_0017AC88(const char *path) {
    return func_0017AB28(path, 0, PATH_CURRENT);
}

// Empty in this build.
void func_0017ACB8(void) {
}

// Start closed, with no flags set.
Class_002BD8E0::Class_002BD8E0() {
    handle = FILE_CLOSED;
    flags = 0;
}

// Close the file before releasing its storage.
Class_002BD8E0::~Class_002BD8E0() {
    Close();
}

// Record the result of either kind of open. The padded failure label in both
// callers shows the assert.
inline void SetFileHandle(Class_002BD8E0 *file, int result) {
    file->handle = result;
    int size;
    if (result >= 0) {
        GAME_ASSERT();
        size = D_0029BE50->files[result].size;
    } else {
        size = -1;
    }
    file->size = size;
}

// Complete a queued open.
void func_0017AD30(int handle, long user) {
    Class_002BD8E0 *file = (Class_002BD8E0 *)(int)user;
    SetFileHandle(file, handle);
}

// Send an asynchronous open with the caller's completion routine. The request
// has its own place in Open's frame, and written out there it does not match.
inline void QueueFileOpen(const char *name, unsigned int flags, SndCallback callback, long user) {
    FileOpenRequest request(name, flags);
    request.sync = 0;
    func_0026CA90(SMPD, SMPD_OPEN, sizeof(request), &request, callback, user);
}

// Open immediately or queue the request and let the callback set the size.
// Only the order of the register saves and the flag test shows the assert.
bool Class_002BD8E0::Open(const char *name, unsigned int openFlags) {
    GAME_ASSERT();
    flags = openFlags;
    position = 0;
    if (openFlags & FILE_SYNC) {
        FileOpenRequest request(name, openFlags);
        request.sync = 1;
        SetFileHandle(this, func_0026CA18(SMPD, SMPD_OPEN, sizeof(request), &request));
        return handle >= 0;
    }
    size = handle = FILE_OPEN_PENDING;
    QueueFileOpen(name, openFlags, func_0017AD30, (unsigned int)this);
    return true;
}

// A closed or pending file has no name. The lookup has a padded label.
const char *Class_002BD8E0::Name() {
    if (handle >= 0) {
        GAME_ASSERT();
        return D_0029BE50->files[handle].name;
    }
    return 0;
}

// Wait for a pending open, then release the handle. The padded label after the
// wait shows an assert between the loop head and there. Before or after the
// poll, or after the loop, it gives the same code.
void Class_002BD8E0::Close() {
    while (handle == FILE_OPEN_PENDING) {
        func_0026B918();
    }
    GAME_ASSERT();
    if (handle >= 0) {
        func_0017B0C8(handle);
        func_0026C980(SMPD, SMPD_CLOSE, handle, 0, 0, 0, 0);
    }
    handle = FILE_CLOSED;
}

// An asynchronous read must clear both the callback flag and the IOP status.
bool Class_002BD8E0::Done() {
    if (flags & FILE_SYNC) {
        return true;
    }
    if (flags & FILE_READ_PENDING) {
        return false;
    }
    return D_0029BE50->files[handle].status == 0;
}

// Mark a queued read complete.
void func_0017AFC0(int, long user) {
    Class_002BD8E0 *file = (Class_002BD8E0 *)(int)user;
    file->flags &= ~FILE_READ_PENDING;
}

// Read and wait. The padded label of the asynchronous path in Read shows the
// assert.
inline void ReadFileNow(int handle, void *dst, unsigned int count) {
    GAME_ASSERT();
    snd_DoExternCall(SMPD, SMPD_READ, handle, (int)dst, count, 1, 0);
}

// The same without waiting. Only the order of the outgoing arguments shows this
// assert. Written out in Read, with or without it, the call does not match.
inline void QueueFileRead(int handle, void *dst, unsigned int count, SndCallback callback, long user) {
    GAME_ASSERT();
    func_0026C9C8(SMPD, SMPD_READ, handle, (int)dst, count, 0, 0, callback, user);
}

// Clamp the request to the remaining bytes and advance before submitting it.
// Only the order of the size and position loads shows the assert.
unsigned int Class_002BD8E0::Read(void *dst, unsigned int count, int) {
    if (!count) {
        return 0;
    }
    FlushCache(0);
    GAME_ASSERT();
    unsigned int remaining = size - position;
    if (remaining < count) {
        count = remaining;
    }
    if (!count) {
        return 0;
    }
    position += count;
    if (flags & FILE_SYNC) {
        ReadFileNow(handle, dst, count);
    } else {
        flags |= FILE_READ_PENDING;
        QueueFileRead(handle, dst, count, func_0017AFC0, (long)this);
    }
    return count;
}

// Free the first slot containing this handle.
void func_0017B0C8(int handle) {
    for (int i = 0; i < FILE_HANDLE_COUNT; i++) {
        if (D_0029C4F0[i] == handle) {
            D_0029C4F0[i] = FILE_CLOSED;
            return;
        }
    }
}

// Copy up to count bytes from memory.
unsigned int Class_002BD8A8::Read(void *dst, unsigned int count, int) {
    unsigned int i;
    for (i = 0; left && i < count; i++) {
        ((char *)dst)[i] = *data;
        data++;
        left--;
    }
    return i;
}

// A memory file is done when the buffer is exhausted.
bool Class_002BD8A8::Done() {
    return left == 0;
}

// Copy into the same buffer. Write uses a signed byte count.
int Class_002BD8A8::Write(const char *src, int count) {
    int i;
    for (i = 0; left && i < count; i++) {
        *data = src[i];
        data++;
        left--;
    }
    return i;
}
