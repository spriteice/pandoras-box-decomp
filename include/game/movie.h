#ifndef GAME_MOVIE_H
#define GAME_MOVIE_H

#include "game/assert.h"
#include "game/file.h"
#include "game/heap.h"
#include "game/ipu.h"
#include "game/libmpeg.h"
#include "game/snd.h"

const int MOVIE_SOUND_OFF = 0;
const int MOVIE_SOUND_STREAM = 1;

extern int D_00304CEC;              // sound buffer address on the I/O processor
extern int D_00304CF0;              // sound buffer size in bytes
extern int D_00304CF4;              // playback started
extern int D_00304CF8;              // total bytes sent
extern int D_00304CFC;              // write position in the sound buffer
extern int D_00304D00;              // cleared on setup
extern void *D_00304D04;            // address supplied at setup
extern int D_00304D08;              // sound mode

const int MOVIE_BLOCK_SIZE = 0x4000;
const int MOVIE_BLOCK_COUNT = 16;

const int MOVIE_OPENING = 0;
const int MOVIE_READING = 1;
const int MOVIE_IDLE = 2;
const int MOVIE_ENDED = 3;

struct MovieBlock {
    char data[MOVIE_BLOCK_SIZE];    // 0x0
};

// Reads a movie file into a ring of blocks. The constructor at 0x002341B8 and
// the destructor at 0x002341E0 only call the file's and store no table, so the
// file is a member and not a base.
struct MovieReader {
    Class_002BD8E0 file;            // 0x0
    MovieBlock *buffer;             // 0x14
    int writeIndex;                 // 0x18
    int freeBlocks;                 // 0x1C
    int readIndex;                  // 0x20
    int filledBlocks;               // 0x24
    int state;                      // 0x28

    // The assert shows in two padded labels: the failed read in Poll and the
    // null test after Take.
    MovieBlock *At(int index) {
        GAME_ASSERT();
        return buffer + index;
    }

    // Advance the reader by one state. The padded label after the switch shows
    // the assert of the failed read.
    void Poll() {
        func_0026B918();
        switch (state) {
        case MOVIE_OPENING:
            if (file.handle != FILE_OPEN_PENDING) {
                state = MOVIE_IDLE;
            }
            break;
        case MOVIE_READING:
            if (file.Done()) {
                state = MOVIE_IDLE;
                filledBlocks++;
                writeIndex = (writeIndex + 1) % MOVIE_BLOCK_COUNT;
            }
            break;
        case MOVIE_IDLE:
            if (freeBlocks) {
                freeBlocks--;
                if (file.Read(At(writeIndex), sizeof(MovieBlock), sizeof(MovieBlock))) {
                    state = MOVIE_READING;
                } else {
                    GAME_ASSERT();
                    state = MOVIE_ENDED;
                }
            }
            break;
        }
    }

    bool Full() {
        return filledBlocks >= MOVIE_BLOCK_COUNT;
    }

    // Mark all blocks as free.
    void Reset() {
        freeBlocks = MOVIE_BLOCK_COUNT;
        writeIndex = 0;
        readIndex = 0;
        filledBlocks = 0;
    }

    // Allocate the ring and start to open the file.
    void Open(const char *name, unsigned int flags) {
        buffer = (MovieBlock *)AllocateAligned(MOVIE_BLOCK_COUNT * sizeof(MovieBlock), 0x40);
        file.Open(name, flags);
        Reset();
        state = MOVIE_OPENING;
    }

    void Close() {
        func_0013DB98(buffer);
        buffer = 0;
        file.Close();
        Reset();
        state = MOVIE_IDLE;
    }

    // Poll, then release the oldest filled block, or return null. With the poll
    // in the caller, func_00188848 does not match.
    MovieBlock *Take() {
        Poll();
        MovieBlock *block = 0;
        if (filledBlocks) {
            block = At(readIndex);
            readIndex = (readIndex + 1) % MOVIE_BLOCK_COUNT;
            filledBlocks--;
            freeBlocks++;
        }
        return block;
    }
};

// What the sound data is. func_0018A6A8 maps 1, 2 and 3 to the stream types 2, 3
// and 4 of libmpeg, which are PCM, ADPCM and other data. An enum matches the order
// of loads and stores at the start of func_0018A8F8, and an int does not.
enum MovieAudioType {
    MOVIE_AUDIO_NONE,
    MOVIE_AUDIO_PCM,
    MOVIE_AUDIO_ADPCM,
    MOVIE_AUDIO_DATA
};

// The current movie. func_00189020 fills the fields 0x80 to 0x94.
struct MovieInfo {
    char name[0x80];                // 0x0  without its extension
    int unk80;                      // 0x80
    int unk84;                      // 0x84
    int unk88;                      // 0x88
    int container;                  // 0x8C
    int videoType;                  // 0x90
    MovieAudioType soundType;       // 0x94
    int soundChannel;               // 0x98
    Heap *heap;                     // 0x9C
    int start;                      // 0xA0
    int channelMask;                // 0xA4  sound channels to silence
};

// Sound channels for a movie that does not use the caller's.
struct MovieChannelMask {
    const char *name;               // 0x0
    int mask;                       // 0x4
};

const int MOVIE_MASK_COUNT = 3;

const int MOVIE_CONTAINER_NONE = 0; // the file holds only picture data
const int MOVIE_CONTAINER_PSS = 1;  // MPEG program stream

const int MOVIE_VIDEO_MPEG = 2;     // 0 and 1 are two formats for the IPU

// Start of the sound data. func_0018AC20 multiplies the two known fields.
struct MovieAudioHeader {
    char pad0[0x10];                // 0x0
    int unk10;                      // 0x10
    int unk14;                      // 0x14
    char pad18[0x10];               // 0x18
};

// Start of the picture data of video types 0 and 1.
struct MovieVideoHeader {
    char pad0[8];                   // 0x0
    unsigned short width;           // 0x8
    unsigned short height;          // 0xA
    int frameCount;                 // 0xC
};

// The display packet of one picture buffer.
struct MoviePacket {
    unsigned int data;              // 0x0  DMA address
    char pad4[0x1C];                // 0x4
};

const int MOVIE_BUFFER_COUNT = 2;

// Supply up to size bytes of the movie. A negative result ends it, and 0 means
// that no data is ready.
typedef int (*MovieRead)(void *dst, int size, const char *path);
// Called once before the first read.
typedef void (*MovieOpen)(const char *path);

// Takes sound data from a ring: its start and size, the read position, the bytes
// held and func_00189A88's own argument.
typedef int (*MovieSound)(char *ring, unsigned int size, unsigned int position, unsigned int held,
                          int);

// Decodes a movie from its input buffer into rings for the picture and the
// sound data. The one at 0x00304DC8 belongs to func_00189020.
struct MoviePlayer {
    MpegDecoder decoder;            // 0x0
    char *input;                    // 0x48
    int inputLeft;                  // 0x4C  bytes at the end of input not used yet
    int frameCount;                 // 0x50
    int framesDecoded;              // 0x54
    unsigned int width;             // 0x58
    unsigned int height;            // 0x5C
    MovieRead read;                 // 0x60
    MovieOpen open;                 // 0x64  may be null
    const char *path;               // 0x68  argument of both callbacks
    int bufferWidth;                // 0x6C  of the display
    IpuDmaState ipuDma;             // 0x70
    unsigned int frames[MOVIE_BUFFER_COUNT];    // 0x94  DMA addresses
    unsigned int rawFrames[MOVIE_BUFFER_COUNT]; // 0x9C  for formats 0x102 and 0x103
    void *decoderWork;              // 0xA4
    MoviePacket packets[MOVIE_BUFFER_COUNT];    // 0xA8
    char *videoRing;                // 0xE8
    int videoRingSize;              // 0xEC
    char *videoWrite;               // 0xF0
    char *videoUsed;                // 0xF4  start of the data still in use
    char *videoSend;                // 0xF8  next data to send
    char *audioRing;                // 0xFC
    int audioRingSize;              // 0x100
    int audioRead;                  // 0x104
    int audioHeld;                  // 0x108
    MovieAudioHeader audioHeader;   // 0x10C
    int audioFull;                  // 0x134  a packet did not fit
    int audioHeaderHeld;            // 0x138
    int container;                  // 0x13C
    int videoType;                  // 0x140
    MovieAudioType audioType;       // 0x144
    int soundChannel;               // 0x148
    int format;                     // 0x14C  of the pixels
    int twoBuffers;                 // 0x150
    int readError;                  // 0x154
};

extern MovieReader D_002FDE10;
extern MovieInfo D_00304D10;
extern Heap *D_00304DB8;            // heap "mpeg" for the running movie
extern void *D_00304DBC;            // its memory
extern unsigned int D_00304DC0;     // upload packet of the current picture
extern unsigned int D_00304DC4;     // and of the first one
extern MoviePlayer D_00304DC8;
extern MoviePlayer *D_00304F20;
extern int D_0029C838;              // step of func_00189020, 0 without a movie
extern int D_0029C83C;              // releasing a button may end the movie
extern int D_0029C840;              // releasing the triangle button ended it
extern unsigned int D_0029C850;     // flags for opening the movie file
extern MovieChannelMask D_0029C858[MOVIE_MASK_COUNT];
extern int D_0029C870;              // take several steps in one call
extern int D_0029C848;              // initially 1, blocks delivery until cleared

extern "C" {
void func_001882E8(int mode, void *arg);
int func_00188380(char *buffer, unsigned int size, unsigned int offset, unsigned int count, int);
int func_001883C8(void);
void func_00188408(void);
void func_00188478(void);
int func_001884B0(int dst1, int len1, int dst2, int len2, char *src1, int n1, char *src2, int n2);
void func_00188610(int dst, void *src, int size, int wait);
int func_00188688(char *buffer, unsigned int size, unsigned int offset, unsigned int count);
void func_00188838(const char *path);
int func_00188848(void *dst, int size, const char *path);
void func_00188B80(void *user);
void func_00188CA0(const char *name, Heap *heap, int channelMask, int);
void func_00188E80(int);
int func_00188ED8(void);
int func_00188EF0(void);
void func_00188F00(int);
int func_00188F10(void);
void func_00188F20(void);
void func_00189020(void);
int func_001899E0(unsigned int *packet, int frameBuffer);
void func_00189A88(MovieSound sound, int arg);
int func_00189B00(void);
void func_00189B78(void);
void func_00189B98(void);
void *func_00189880(unsigned int align, unsigned int size);
void func_001898C0(void);
int func_00189958(MoviePlayer *player, int container, int videoType, MovieAudioType audioType,
                  int soundChannel, MovieOpen open, MovieRead read, const char *path,
                  int twoBuffers, int bufferWidth, int format);
int func_00189BD0(int first, MoviePlayer *player, int container, int videoType,
                  MovieAudioType audioType, int soundChannel, MovieOpen open, MovieRead read,
                  const char *path, int twoBuffers, int bufferWidth, int format);
int func_0018A170(void);
void func_0018A5E0(int output);
void func_0018A6A8(int channel);
int func_0018A788(MpegDecoder *decoder, MpegPacket *packet, void *user);
int func_0018A8F8(MpegDecoder *decoder, MpegPacket *packet, void *user);
int func_0018AAA8(MpegDecoder *decoder, void *data, void *user);
int func_0018ABE0(MpegDecoder *decoder, void *data, void *user);
int func_0018AC18(MpegDecoder *decoder, void *data, void *user);
int func_0018AC20(int wait);
}

#endif
