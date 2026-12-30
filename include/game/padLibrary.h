#ifndef GAME_PADLIBRARY_H
#define GAME_PADLIBRARY_H

// The pad and vibration libraries, named by tools/libid.py (docs/libraries.md).
// sceVibSetActParam copies the second block first. Both sizes count bytes.
struct PadSocketParams {
    int unk0;                       // 0x0  the game sets 2
    int port;                       // 0x4
    int slot;                       // 0x8
    char padC[0x14];                // 0xC
};

extern "C" {
int scePad2Init(int mode);
int scePad2End(void);
int scePad2CreateSocket(PadSocketParams *params, void *buffer);
int scePad2DeleteSocket(int socket);
int scePad2GetState(int socket);
int scePad2GetButtonProfile(int socket, unsigned char *profile);
int scePad2Read(int socket, unsigned char *data);
int sceVibGetProfile(int socket, unsigned char *profile);
int sceVibSetActParam(int socket, int paramSize, const unsigned char *param, int dataSize,
                      const unsigned char *data);
}

#endif
