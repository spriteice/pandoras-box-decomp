#ifndef GAME_PADLIBRARY_H
#define GAME_PADLIBRARY_H

// The pad and vibration libraries, named by tools/libid.py (docs/libraries.md).
// The parameters are our reading of the callers.
extern "C" {
int scePad2GetState(int socket);
int scePad2GetButtonProfile(int socket, unsigned char *profile);
int scePad2Read(int socket, unsigned char *data);
int sceVibGetProfile(int socket, unsigned char *profile);
int sceVibSetActParam(int socket, int profileSize, unsigned char *profile, int dataSize,
                      unsigned char *data);
}

#endif
