#ifndef GAME_SND_H
#define GAME_SND_H

// 989snd passes the result and the caller's 64-bit value to the callback.
typedef void (*SndCallback)(int result, long user);

// Id of the game's own sound module, passed to the calls below.
const unsigned int SMPD = 0x534D5044;

extern "C" {
// Start the library.
int func_0026B6D0(int flags);
// Poll for completion and run callbacks. Returns 1 while busy.
int func_0026B918(void);
// Wait for command 1, then clear D_002A1344.
void func_0026BB30(void);
// Queue command 0x41 with no data. The callback receives the reply.
void func_0026BB68(SndCallback callback, long user);
// Queue a group volume with command 9. Command 0xA waits for the volume.
void func_0026BCF0(int group, int volume);
int func_0026BD28(int group);
// Queue the sound mode as one word in command 0xB, with no callback.
void func_0026BD58(int mode);
// Queue three words with command 0x4E and one with command 0x64.
void func_0026BDA0(int, int, int);
void func_0026BDE0(int);
// The group update requests command 0x42 for indices 0 and 1.
void func_0026BEF8(int index, SndCallback callback, long user);
// Defer dispatch of queued commands. The queue can still flush when full.
void func_0026C5E8(void);
// Allow dispatch again and poll once.
void func_0026C5F8(void);
// Queue two words with command 0xE.
void func_0026C728(int, int);
// Command 0xF takes three words. The group sends 2 and the reverb value twice.
void func_0026C760(int, int, int);
// Queue commands 0x4A and 0x4B with no data.
void func_0026C7E0(SndCallback callback, long user);
void func_0026C818(SndCallback callback, long user);

// Set up, close, start and query the movie sound stream.
int func_0026C848(int size, int, int step, int, int, int kind);
int func_0026C8A0(void);
int func_0026C8C8(int buffer, int size, int start, int, int);
int func_0026C900(void);
// Set the movie's GS memory: three buffers in pages and the texture buffer in
// blocks of 256 bytes. The texture's width is always 12.
void func_0026CAD8(int, int, int, int texture);
void func_0026CB08(int mode, int);
void func_0026CB90(void);
void func_0026CC80(unsigned int width, unsigned int height, int aspect, int texture);
// Queue a picture's upload packet. Waits while two are queued.
void func_0026CDB8(unsigned int packet);
void func_0026CE30(void);
// Whether the queue of pictures is empty and two more calls have passed. Always 1
// if the mode is neither 1 nor 3.
int func_0026CE98(void);
// Remove the handler held in D_0030A328 from a table of eight.
void func_0026CEF8(void);
// Register the callback for waits.
void func_0026D318(void (*callback)(void *user), void *user);
// Run the registered wait callback with its user argument, if there is one.
void func_0026D330(void);

// Send five argument words and wait for the result.
int snd_DoExternCall(unsigned int id, int command, int a, int b, int c, int d, int e);
// Queue the same call without waiting.
void func_0026C980(unsigned int id, int command, int a, int b, int c, int d, int e);
// Queue the call and request a callback.
void func_0026C9C8(unsigned int id, int command, int a, int b, int c, int d, int e,
                   SndCallback callback, long user);

// Send a block of data and wait for the result.
int func_0026CA18(unsigned int id, int command, int size, const void *data);
// Send the block and request a callback.
void func_0026CA90(unsigned int id, int command, int size, const void *data,
                   SndCallback callback, long user);
}

extern int D_0030A310;              // texture buffer of the movie, in blocks of 256 bytes
extern int D_0030A314;              // and its width, 12

#endif
