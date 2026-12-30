#ifndef GAME_PADLIBRARY_H
#define GAME_PADLIBRARY_H

// The pad and vibration libraries, named by tools/libid.py (docs/libraries.md).
// Open sets only the first three words. The library copies the whole block.
struct PadSocketParams {
    unsigned int flags;             // 0x0  Open sets 2 and the library adds bit 0
    int port;                       // 0x4
    int slot;                       // 0x8
    int unkC;                       // 0xC
    char unk10[16];                 // 0x10
};

extern "C" {
int scePad2Init(int mode);
int scePad2End(void);
int scePad2CreateSocket(const PadSocketParams *params, void *buffer);
int scePad2DeleteSocket(int socket);
int scePad2GetState(int socket);
int scePad2GetButtonProfile(int socket, unsigned char *profile);
int scePad2Read(int socket, unsigned char *data);
int sceVibGetProfile(int socket, unsigned char *profile);
// The library copies the second block first. Both sizes count bytes.
int sceVibSetActParam(int socket, int paramSize, const unsigned char *param, int dataSize,
                      const unsigned char *data);
}

#endif
