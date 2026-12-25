#include "game/movie.h"

const int INPUT_SIZE = 0x4000;

const int VIDEO_IPU0 = 0;
const int VIDEO_IPU1 = 1;
const int VIDEO_MPEG = 2;

// Feed the player without waiting for data.
void func_00189B78(void) {
    func_0018AC20(0);
}

// Release the decoder of an MPEG movie.
void func_00189B98(void) {
    if (D_00304F20->videoType == VIDEO_MPEG) {
        func_0026FE50(&D_00304F20->decoder);
    }
}

inline void *Uncached(void *p) {
    return (void *)(((unsigned int)p & 0x0FFFFFFF) | 0x20000000);
}

// Copy a packet into the video ring. Return 0 if it does not fit.
int func_0018A788(MpegDecoder *, MpegPacket *packet, void *) {
    if ((D_00304F20->videoType == VIDEO_IPU0 || D_00304F20->videoType == VIDEO_IPU1)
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

// Drop the part of a sample block at the end of the sound data.
inline void TrimAudio(MoviePlayer *player) {
    GAME_ASSERT();
    if (player->audioType == 1) {
        player->audioHeld %= 1024;
    } else if (player->audioType == 2) {
        player->audioHeld %= player->audioHeader.unk14 * player->audioHeader.unk10;
    } else if (player->audioType == 3) {
        player->audioHeld %= 512;
    }
}

// Feed the player from its input, reading more when it is used up. Return the
// number of bytes used.
int func_0018AC20(int wait) {
    char *source;
    int used;
    if (D_00304F20->container == MOVIE_CONTAINER_NONE) {
        if (D_00304F20->inputLeft == 0) {
            while (1) {
                D_00304F20->inputLeft = D_00304F20->read(D_00304F20->input, INPUT_SIZE,
                                                         D_00304F20->path);
                if (D_00304F20->inputLeft < 0) {
                    D_00304F20->readError = 1;
                    return 0;
                }
                if (D_00304F20->inputLeft) {
                    break;
                }
                if (!wait) {
                    return 0;
                }
            }
        }
        MpegPacket packet;
        packet.size = D_00304F20->inputLeft;
        packet.data = D_00304F20->input;
        used = func_0018A788(&D_00304F20->decoder, &packet, 0) ? packet.size : 0;
        D_00304F20->inputLeft -= used;
        return used;
    }
    if (D_00304F20->inputLeft) {
        source = D_00304F20->input - (D_00304F20->inputLeft - INPUT_SIZE);
    } else {
        while (1) {
            D_00304F20->inputLeft = D_00304F20->read(D_00304F20->input, INPUT_SIZE,
                                                     D_00304F20->path);
            if (D_00304F20->inputLeft < 0) {
                D_00304F20->readError = 1;
                return 0;
            }
            if (D_00304F20->inputLeft) {
                break;
            }
            if (!wait) {
                return 0;
            }
        }
        source = D_00304F20->input;
    }
    D_00304F20->audioFull = 0;
    while (1) {
        used = sceMpegDemuxPss(&D_00304F20->decoder, source, D_00304F20->inputLeft);
        if (used) {
            break;
        }
        if (!wait) {
            break;
        }
        if (!D_00304F20->audioFull) {
            break;
        }
        TrimAudio(D_00304F20);
    }
    D_00304F20->inputLeft -= used;
    return used;
}
