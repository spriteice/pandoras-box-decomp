#include "game/movie.h"
#include "game/libkernl.h"

const int MOVIE_INPUT_SIZE = 0x4000;
const int MOVIE_VIDEO_RING_SIZE = 0x40000;
const int MOVIE_WORK_SIZE = 0x2800;
const int MOVIE_SEND_SIZE = 0x2000;

// Allocate on the current heap.
void *func_00189880(unsigned int align, unsigned int size) {
    return AllocateAligned(size, align);
}

// Set up the decoder and its two DMA channels. Nothing reads the version. The
// original has an explicit nop after the copy, perhaps from a macro that stores
// the version.
void func_001898C0(void) {
    char version[] = "PsIIShlMpeg 1230";
    asm("nop");
    sceIpuInit();
    sceMpegInit();
    func_0026ED20(DMA_FROM_IPU, 0, 0, 0, 0, 0, 0);
    func_0026ED20(DMA_TO_IPU, 1, 0, 0, 0, 0, 0);
}

// Set up a player for its first movie.
int func_00189958(MoviePlayer *player, int container, int videoType, int audioType,
                  int soundChannel, MovieOpen open, MovieRead read, const char *path,
                  int twoBuffers, int bufferWidth, int format) {
    return func_00189BD0(1, player, container, videoType, audioType, soundChannel, open, read, path,
                         twoBuffers, bufferWidth, format);
}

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

// Stop both of the IPU's channels while DMA is suspended.
inline void StopIpuDma() {
    DIntr();
    *(volatile unsigned int *)DMA_ENABLE_WRITE = DMA_SUSPEND;
    *(volatile unsigned int *)DMA3_CONTROL = 0;
    *(volatile unsigned int *)DMA3_COUNT = 0;
    *(volatile unsigned int *)DMA4_CONTROL = 0;
    *(volatile unsigned int *)DMA4_COUNT = 0;
    *(volatile unsigned int *)DMA_ENABLE_WRITE = 0;
    asm volatile("sync");
    EIntr();
}

// Bits per pixel in the display buffer. Only the instruction order shows the
// assert. The same order shows that just the 16 bit formats return at once.
inline int MovieBitsPerPixel(int format) {
    int bits;
    switch (format) {
    case 0x100:
    case 0x101:
        bits = 32;
        break;
    case 0x102:
    case 0x103:
        return 16;
    default:
        GAME_ASSERT();
        bits = 32;
        break;
    }
    return bits;
}

// Set up the player, or restart it without new buffers. The padded label before
// the sound ring's allocation shows an assert at the end of the switch or just
// after it. The addresses of the frames and packets are integers. As pointers
// they lead to another order of loads and stores. The game always passes 1 for
// first.
int func_00189BD0(int first, MoviePlayer *player, int container, int videoType, int audioType,
                  int soundChannel, MovieOpen open, MovieRead read, const char *path,
                  int twoBuffers, int bufferWidth, int format) {
    int bpp = 0;
    D_00304F20 = player;
    StopIpuDma();
    player->readError = 0;
    if (first) {
        FlushCache(0);
        player->input = (char *)func_00189880(0x40, MOVIE_INPUT_SIZE);
        if (!player->input) {
            return 0;
        }
        player->videoRing = (char *)func_00189880(0x40, MOVIE_VIDEO_RING_SIZE);
        if (!player->videoRing) {
            return 0;
        }
        player->read = read;
        player->open = open;
        player->soundChannel = soundChannel;
        player->videoRingSize = MOVIE_VIDEO_RING_SIZE;
        player->bufferWidth = bufferWidth;
        player->path = path;
        player->container = container;
        player->videoType = videoType;
        player->audioType = audioType;
        player->format = format;
        player->twoBuffers = twoBuffers;
    }
    player->inputLeft = 0;
    player->videoUsed = player->videoRing;
    player->videoWrite = player->videoRing + 0x40;
    player->videoSend = player->videoRing + 0x40;
    if (audioType) {
        if (first) {
            switch (player->audioType) {
            case 2:
                player->audioRingSize = 0x8000;
                break;
            case 1:
            case 3:
                player->audioRingSize = 0x19000;
                break;
            default:
                GAME_ASSERT();
                break;
            }
            player->audioRing = (char *)func_00189880(0x40, player->audioRingSize);
            if (!player->audioRing) {
                return 0;
            }
        } else {
            player->audioRingSize = 0;
        }
        player->audioRead = 0;
        player->audioHeld = 0;
        player->audioHeaderHeld = 0;
    }
    if (player->open) {
        player->open(path);
    }
    player->framesDecoded = 0;
    if (first && container == MOVIE_CONTAINER_PSS) {
        void *work = AllocateAligned(MOVIE_WORK_SIZE, 0x80);
        sceMpegCreate(&player->decoder, work, MOVIE_WORK_SIZE);
        func_0018A6A8(player->soundChannel);
        // A bug of the original: the first feed below still uses this decoder.
        func_0013DB98(work);
    }
    if (!func_0018AC20(1)) {
        return 0;
    }
    if (videoType == 0 || videoType == 1) {
        if (first) {
            MovieVideoHeader *header = (MovieVideoHeader *)player->videoSend;
            player->width = header->width;
            player->height = header->height;
            player->frameCount = header->frameCount;
        }
        player->videoSend += sizeof(MovieVideoHeader);
    } else if (first) {
        unsigned char *header = (unsigned char *)player->videoSend;
        player->width = (header[4] << 4) | (header[5] >> 4);
        player->height = ((header[5] & 0xF) << 8) | header[6];
    }
    if (videoType == MOVIE_VIDEO_MPEG || container == MOVIE_CONTAINER_PSS) {
        if (first) {
            unsigned int size;
            if (videoType == 0 || videoType == 1) {
                size = MOVIE_WORK_SIZE;
            } else {
                size = player->width * player->height * 9 / 2 + MOVIE_WORK_SIZE;
            }
            player->decoderWork = func_00189880(0x80, size);
            if (!player->decoderWork) {
                return 0;
            }
            sceMpegCreate(&player->decoder, player->decoderWork, size);
            if (videoType == MOVIE_VIDEO_MPEG) {
                sceMpegAddCallback(&player->decoder, 1, func_0018AAA8, 0);
                sceMpegAddCallback(&player->decoder, 4, func_0018ABE0, player);
            }
            sceMpegAddCallback(&player->decoder, 0, func_0018AC18, 0);
            if (container == MOVIE_CONTAINER_PSS) {
                func_0018A6A8(player->soundChannel);
            }
        } else {
            sceMpegReset(&player->decoder);
        }
    }
    if (first) {
        bpp = MovieBitsPerPixel(format);
    }
    for (int i = 0; first && (twoBuffers ? i < 2 : i < 1); i++) {
        unsigned int size = (player->width >> 4) * (player->height >> 4);
        size *= bpp == 16 ? 0x200 : 0x400;
        player->frames[i] = (unsigned int)func_00189880(0x40, size);
        if (!player->frames[i]) {
            return 0;
        }
        if ((player->format == 0x102 || player->format == 0x103)
            && player->videoType == MOVIE_VIDEO_MPEG) {
            unsigned int blocks = (player->width >> 4) * (player->height >> 4);
            player->rawFrames[i] = (unsigned int)func_00189880(0x40, blocks * 0x180);
            if (!player->rawFrames[i]) {
                return 0;
            }
        }
        // A packet has four quadwords of header, six for each transfer and one at
        // the end. Its size is rounded up to 64 bytes.
        if (player->videoType == 0) {
            unsigned int qwords = 6 * (player->width >> 4) * (player->height >> 4) + 5;
            player->packets[i].data = (unsigned int)func_00189880(0x40, ((qwords + 3) >> 2) << 6);
            func_0026EEB0(player->packets[i].data, player->frames[i], player->width >> 4,
                          player->height >> 4, bpp == 16 ? GS_PIXELS_16 : GS_PIXELS_32);
        } else {
            unsigned int qwords = 6 * (player->width >> 4) + 5;
            player->packets[i].data = (unsigned int)func_00189880(0x40, ((qwords + 3) >> 2) << 6);
            func_0026F080(player->packets[i].data, player->frames[i], player->width >> 4,
                          player->height >> 4, bpp == 16 ? GS_PIXELS_16 : GS_PIXELS_32);
        }
    }
    sceIpuStopDMA(&player->ipuDma);
    return 1;
}

// Set the callbacks that take the picture data and one channel of the sound data.
void func_0018A6A8(int channel) {
    if (D_00304F20->videoType == MOVIE_VIDEO_MPEG) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 0, 0, func_0018A788, 0);
    } else {
        sceMpegAddStrCallback(&D_00304F20->decoder, 1, 0, func_0018A788, 0);
    }
    if (D_00304F20->audioType == 1) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 2, channel, func_0018A8F8, 0);
    } else if (D_00304F20->audioType == 2) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 3, channel, func_0018A8F8, 0);
    } else if (D_00304F20->audioType == 3) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 4, channel, func_0018A8F8, 0);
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

// The decoder has used up its data: send it more from the video ring. The padded
// label after the failed feed shows an assert there, and the instruction order
// places it on the way out after a read error.
int func_0018AAA8(MpegDecoder *, void *, void *) {
    if (*(volatile unsigned int *)DMA4_CONTROL & DMA_BUSY) {
        return 1;
    }
    D_00304F20->videoUsed = D_00304F20->videoSend;
    int held = D_00304F20->videoWrite - D_00304F20->videoSend;
    if (held < 0) {
        held += D_00304F20->videoRingSize;
    }
    while (held < MOVIE_SEND_SIZE) {
        if (!func_0018AC20(1)) {
            if (D_00304F20->readError) {
                GAME_ASSERT();
                return 1;
            }
            held += 15;
            break;
        }
        held = D_00304F20->videoWrite - D_00304F20->videoSend;
        if (held < 0) {
            held += D_00304F20->videoRingSize;
        }
    }
    unsigned int size = held & 0xFFFFFFF0;
    if (size > MOVIE_SEND_SIZE) {
        size = MOVIE_SEND_SIZE;
    }
    if (D_00304F20->videoUsed + size > D_00304F20->videoRing + D_00304F20->videoRingSize) {
        size = D_00304F20->videoRing + D_00304F20->videoRingSize - D_00304F20->videoUsed;
    }
    func_0026ED68(DMA_TO_IPU, D_00304F20->videoUsed, size >> 4);
    D_00304F20->videoSend = D_00304F20->videoUsed + size;
    if (D_00304F20->videoSend >= D_00304F20->videoRing + D_00304F20->videoRingSize) {
        D_00304F20->videoSend -= D_00304F20->videoRingSize;
    }
    return 1;
}

// Wait for the IPU.
int func_0018ABE0(MpegDecoder *, void *, void *) {
    while (sceIpuSync(IPU_SYNC_POLL, 0)) {
        func_0026D330();
    }
    return 1;
}

// Nothing to do for this event.
int func_0018AC18(MpegDecoder *, void *, void *) {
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
