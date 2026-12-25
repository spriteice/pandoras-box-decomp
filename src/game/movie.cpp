#include "game/movie.h"
#include "game/libkernl.h"
#include "game/snd.h"

const int MOVIE_SOUND_BUFFER_SIZE = 0x4000;
const int MOVIE_SOUND_STEP = 0x400;
const int MOVIE_SOUND_ADDRESS_MASK = 0xFFFFFF;

// Set up the sound buffer and reset both byte counters. Only the instruction
// order shows the assert after the buffer address is stored.
void func_001882E8(int mode, void *arg) {
    D_00304D04 = arg;
    D_00304D08 = mode;
    int kind = 0;
    if (mode == MOVIE_SOUND_STREAM) {
        D_00304CF0 = MOVIE_SOUND_BUFFER_SIZE;
        kind = 2;
    } else {
        D_00304CF0 = 0;
    }
    if (D_00304CF0) {
        D_00304CEC = func_0026C848(D_00304CF0, 0x1000, MOVIE_SOUND_STEP, 0, 8, kind);
        GAME_ASSERT();
    }
    D_00304CF4 = 0;
    D_00304CF8 = 0;
    D_00304CFC = 0;
    D_00304D00 = 0;
}

// Send sound data in streaming mode. The common exit is padded.
int func_00188380(char *buffer, unsigned int size, unsigned int offset, unsigned int count, int) {
    switch (D_00304D08) {
    case MOVIE_SOUND_OFF:
        return 0;
    case MOVIE_SOUND_STREAM:
        return func_00188688(buffer, size, offset, count);
    default:
        GAME_ASSERT();
        return 0;
    }
}

// Whether the sound buffer has been filled once. With sound off there is none
// to fill. The common exit is padded.
int func_001883C8(void) {
    switch (D_00304D08) {
    case MOVIE_SOUND_OFF:
        return 1;
    case MOVIE_SOUND_STREAM:
        return D_00304CF8 >= D_00304CF0;
    default:
        GAME_ASSERT();
        return 0;
    }
}

// Start playback at the beginning of the sound buffer.
void func_00188408(void) {
    switch (D_00304D08) {
    case MOVIE_SOUND_STREAM:
        func_0026C8C8(D_00304CEC, D_00304CF0 / MOVIE_SOUND_STEP * MOVIE_SOUND_STEP,
                      D_00304CEC, 0, 0);
        break;
    case MOVIE_SOUND_OFF:
        break;
    }
    D_00304CF4 = 1;
}

// Close the sound stream if selected.
void func_00188478(void) {
    switch (D_00304D08) {
    case MOVIE_SOUND_STREAM:
        func_0026C8A0();
        break;
    case MOVIE_SOUND_OFF:
        break;
    }
}

// Copy between two ring buffers, each given as the pieces before and after its
// end. Trim the source to the available space and return the bytes sent.
int func_001884B0(int dst1, int len1, int dst2, int len2, char *src1, int n1, char *src2, int n2) {
    int room = len1 + len2;
    int total = n1 + n2;
    if (room < total) {
        int over = total - room;
        if (over >= n2) {
            n1 -= over - n2;
            n2 = 0;
        } else {
            n2 -= over;
        }
    }
    if (n1 >= len1) {
        func_00188610(dst1, src1, len1, 0);
        func_00188610(dst2, src1 + len1, n1 - len1, 0);
        func_00188610(dst2 + n1 - len1, src2, n2, 0);
    } else {
        int rest = len1 - n1;
        if (n2 >= rest) {
            func_00188610(dst1, src1, n1, 0);
            func_00188610(dst1 + n1, src2, rest, 0);
            func_00188610(dst2, src2 + len1 - n1, n2 - rest, 0);
        } else {
            func_00188610(dst1, src1, n1, 0);
            func_00188610(dst1 + n1, src2, n2, 0);
        }
    }
    return n1 + n2;
}

// Queue a transfer, retrying until accepted, and optionally wait for completion.
void func_00188610(int dst, void *src, int size, int wait) {
    if (size > 0) {
        SifDmaPacket packet;
        packet.src = src;
        packet.dst = dst;
        packet.size = size;
        packet.unkC = 0;
        int id;
        do {
            id = sceSifSetDma(&packet, 1);
        } while (!id);
        while (wait && sceSifDmaStat(id) >= 0) {
        }
    }
}

#ifdef NONMATCHING
// Fill the sound buffer, leaving one step before the play position once
// playback starts. The saves precede the playing test and the wrap label is
// padded, which shows the assert. The playing path differs from the original in
// registers and order: there the sum of position and size has a register of its
// own, the divisor is tested earlier and toEnd is computed later.
int func_00188688(char *buffer, unsigned int size, unsigned int offset, unsigned int count) {
    GAME_ASSERT();
    int dst1, len1, dst2, len2;
    if (D_00304CF4) {
        int pos = (func_0026C900() & MOVIE_SOUND_ADDRESS_MASK) - D_00304CEC;
        int room = (pos + D_00304CF0 - D_00304CFC - MOVIE_SOUND_STEP) % D_00304CF0;
        room = room / MOVIE_SOUND_STEP * MOVIE_SOUND_STEP;
        int toEnd = D_00304CF0 - D_00304CFC;
        if (toEnd >= room) {
            dst1 = D_00304CEC + D_00304CFC;
            len1 = room;
            dst2 = 0;
            len2 = 0;
        } else {
            dst1 = D_00304CEC + D_00304CFC;
            len1 = toEnd;
            dst2 = D_00304CEC;
            len2 = room - toEnd;
        }
    } else {
        dst1 = D_00304CEC + (unsigned int)D_00304CF8 % (unsigned int)D_00304CF0;
        len1 = (D_00304CF0 - D_00304CF8) / MOVIE_SOUND_STEP * MOVIE_SOUND_STEP;
        dst2 = 0;
        len2 = 0;
    }
    count = count / MOVIE_SOUND_STEP * MOVIE_SOUND_STEP;
    char *src1 = buffer + offset;
    int n1, n2;
    if (size < offset + count) {
        n1 = size - offset;
        n2 = count - n1;
    } else {
        n1 = count;
        n2 = 0;
    }
    int sent = func_001884B0(dst1, len1, dst2, len2, src1, n1, buffer, n2);
    D_00304CFC = (D_00304CFC + sent) % D_00304CF0;
    D_00304CF8 += sent;
    return sent;
}
#endif

// Allow delivery of movie blocks. The supplied path is ignored.
void func_00188838(const char *) {
    D_0029C848 = 0;
}

// Supply one whole block of the movie file, regardless of the requested size, or
// return 0 when none is ready. Poll even when delivery is disabled.
int func_00188848(void *dst, int size, const char *) {
    D_002FDE10.Poll();
    if (D_0029C848) {
        return 0;
    }
    if (size <= 0) {
        return 0;
    }
    MovieBlock *block = D_002FDE10.Take();
    if (block) {
        *(MovieBlock *)dst = *block;
        return sizeof(MovieBlock);
    }
    return 0;
}
