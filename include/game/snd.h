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

// Set up, close, start and query the movie sound stream.
int func_0026C848(int size, int, int step, int, int, int kind);
int func_0026C8A0(void);
int func_0026C8C8(int buffer, int size, int start, int, int);
int func_0026C900(void);
// Remove the handler held in D_0030A328 from a table of eight.
void func_0026CEF8(void);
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

#endif
