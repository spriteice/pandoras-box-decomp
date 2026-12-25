#ifndef GAME_MOVIE_H
#define GAME_MOVIE_H

#include "game/assert.h"
#include "game/file.h"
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

extern MovieReader D_002FDE10;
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
}

#endif
