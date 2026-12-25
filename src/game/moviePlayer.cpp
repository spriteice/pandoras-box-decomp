#include "game/movie.h"

const int MOVIE_INPUT_SIZE = 0x4000;

// Feed the player without waiting for data.
void func_00189B78(void) {
    func_0018AC20(0);
}

// End the use of the decoder, probably. The library function does nothing.
void func_00189B98(void) {
    if (D_00304F20->videoType == MOVIE_VIDEO_MPEG) {
        func_0026FE50(&D_00304F20->decoder);
    }
}

// The uncached address of the same memory.
inline void *Uncached(void *p) {
    return (void *)(((unsigned int)p & 0x0FFFFFFF) | 0x20000000);
}

// Copy a packet into the video ring, in two pieces if it passes the end. Return
// 0 if it does not fit. In a program stream, a packet of video type 0 or 1
// begins with 4 bytes that are left out.
int func_0018A788(MpegDecoder *, MpegPacket *packet, void *) {
    if ((D_00304F20->videoType == 0 || D_00304F20->videoType == 1)
        && D_00304F20->container == MOVIE_CONTAINER_PSS) {
        packet->data += 4;
        packet->size -= 4;
    }
    int room = D_00304F20->videoUsed - D_00304F20->videoWrite;
    if (room < 0) {
        room += D_00304F20->videoRingSize;
    }
    if (room == 0 && D_00304F20->videoUsed == D_00304F20->videoSend) {
        room = D_00304F20->videoRingSize;
    }
    if (room < packet->size) {
        return 0;
    }
    int wrap = D_00304F20->videoWrite - D_00304F20->videoRing + packet->size
             - D_00304F20->videoRingSize;
    if (wrap > 0) {
        func_00289294(Uncached(D_00304F20->videoWrite), packet->data, packet->size - wrap);
        func_00289294(Uncached(D_00304F20->videoRing), packet->data + (packet->size - wrap), wrap);
        D_00304F20->videoWrite = D_00304F20->videoRing + wrap;
    } else {
        func_00289294(Uncached(D_00304F20->videoWrite), packet->data, packet->size);
        D_00304F20->videoWrite += packet->size;
    }
    return 1;
}

// Feed the player from its input, reading more when it is used up, and return
// the number of bytes used. If `wait` is set, repeat until some are. A packet
// that did not fit into a full sound ring stays in the input. Before the next
// try, only the sound data after the last whole block is kept. The assert shows
// in the padded label after the test for sound type 1. The read loop is there
// twice. None of the inline functions tried for it matches.
int func_0018AC20(int wait) {
    int used;
    if (D_00304F20->container == MOVIE_CONTAINER_NONE) {
        while (!D_00304F20->inputLeft) {
            D_00304F20->inputLeft = D_00304F20->read(D_00304F20->input, MOVIE_INPUT_SIZE,
                                                     D_00304F20->path);
            if (D_00304F20->inputLeft < 0) {
                D_00304F20->readError = 1;
                return 0;
            }
            if (!D_00304F20->inputLeft && !wait) {
                return 0;
            }
        }
        MpegPacket packet;
        packet.size = D_00304F20->inputLeft;
        packet.data = D_00304F20->input;
        used = func_0018A788(&D_00304F20->decoder, &packet, 0) ? packet.size : 0;
        D_00304F20->inputLeft -= used;
        return used;
    }
    char *source;
    if (D_00304F20->inputLeft) {
        source = D_00304F20->input - (D_00304F20->inputLeft - MOVIE_INPUT_SIZE);
    } else {
        while (!D_00304F20->inputLeft) {
            D_00304F20->inputLeft = D_00304F20->read(D_00304F20->input, MOVIE_INPUT_SIZE,
                                                     D_00304F20->path);
            if (D_00304F20->inputLeft < 0) {
                D_00304F20->readError = 1;
                return 0;
            }
            if (!D_00304F20->inputLeft && !wait) {
                return 0;
            }
        }
        source = D_00304F20->input;
    }
    D_00304F20->audioFull = 0;
    while (1) {
        used = sceMpegDemuxPss(&D_00304F20->decoder, source, D_00304F20->inputLeft);
        if (!used && wait && D_00304F20->audioFull) {
            GAME_ASSERT();
            if (D_00304F20->audioType == 1) {
                D_00304F20->audioHeld %= 1024;
            } else if (D_00304F20->audioType == 2) {
                D_00304F20->audioHeld %= D_00304F20->audioHeader.unk14
                                       * D_00304F20->audioHeader.unk10;
            } else if (D_00304F20->audioType == 3) {
                D_00304F20->audioHeld %= 512;
            }
        } else {
            break;
        }
    }
    D_00304F20->inputLeft -= used;
    return used;
}
