#include "game/movie.h"
#include "game/dmaChannel.h"
#include "game/libc.h"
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
int func_00189958(MoviePlayer *player, int container, int videoType, MovieAudioType audioType,
                  int soundChannel, MovieOpen open, MovieRead read, const char *path,
                  int twoBuffers, int bufferWidth, int format) {
    return func_00189BD0(1, player, container, videoType, audioType, soundChannel, open, read, path,
                         twoBuffers, bufferWidth, format);
}

// Decode a picture and set the destination of its GS upload packet. Only format
// 0x102 selects 16 bits here, even though 0x103 also decodes to 16 bits. The
// padded label of the failure return shows the assert. After the call of
// func_0026EE80 it would keep the padding but change the code before the call.
int func_001899E0(unsigned int *packet, int frameBuffer) {
    if (func_0018A170()) {
        int i = 0;
        if ((D_00304F20->framesDecoded - 1) & 1) {
            i = D_00304F20->twoBuffers != 0;
        }
        *packet = D_00304F20->packets[i].data;
        GAME_ASSERT();
        func_0026EE80(D_00304F20->packets[i].data, frameBuffer, D_00304F20->bufferWidth,
                      D_00304F20->format == 0x102 ? GS_PIXELS_16 : GS_PIXELS_32);
        return 1;
    }
    return 0;
}

// Let a callback take sound data from the ring. The callback returns the number of
// bytes used.
void func_00189A88(MovieSound sound, int arg) {
    if (D_00304F20->audioType) {
        int used = sound(D_00304F20->audioRing, D_00304F20->audioRingSize, D_00304F20->audioRead,
                         D_00304F20->audioHeld, arg);
        D_00304F20->audioHeld -= used;
        D_00304F20->audioRead = (D_00304F20->audioRead + used) % D_00304F20->audioRingSize;
    }
}

// Whether the movie has ended.
int func_00189B00(void) {
    if (D_00304F20->readError) {
        return 1;
    }
    switch (D_00304F20->videoType) {
    case 0:
    case 1:
        return D_00304F20->framesDecoded >= D_00304F20->frameCount;
    case MOVIE_VIDEO_MPEG:
        return sceMpegIsEnd(&D_00304F20->decoder);
    default:
        return 0;
    }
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

// Stop the channel that feeds the IPU, and the one that takes its output if
// `output` is set, while DMA is suspended.
inline void StopIpuDma(int output) {
    DIntr();
    *(volatile unsigned int *)DMA_ENABLE_WRITE = DMA_SUSPEND;
    if (output) {
        *(volatile unsigned int *)DMA3_CONTROL = 0;
        *(volatile unsigned int *)DMA3_COUNT = 0;
    }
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
int func_00189BD0(int first, MoviePlayer *player, int container, int videoType,
                  MovieAudioType audioType, int soundChannel, MovieOpen open, MovieRead read,
                  const char *path, int twoBuffers, int bufferWidth, int format) {
    int bpp = 0;
    D_00304F20 = player;
    StopIpuDma(1);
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
            case MOVIE_AUDIO_ADPCM:
                player->audioRingSize = 0x8000;
                break;
            case MOVIE_AUDIO_PCM:
            case MOVIE_AUDIO_DATA:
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

// Pixel depth for the non-MPEG path. An unknown format gives 0, which selects
// the 32-bit decode command but the 16-bit transfer size. Putting the 32-bit
// cases first changes one branch.
inline int MovieDecodedBits(int format) {
    int bits = 0;
    switch (format) {
    case 0x102:
    case 0x103:
        bits = 16;
        break;
    case 0x100:
    case 0x101:
        bits = 32;
        break;
    }
    return bits;
}

// Reset the IPU and clear its input.
inline void ResetIpu() {
    *(volatile unsigned int *)IPU_CONTROL = IPU_RESET;
    sceIpuSync(IPU_SYNC_WAIT, 0);
    *(volatile unsigned int *)IPU_COMMAND = 0;
    sceIpuSync(IPU_SYNC_WAIT, 0);
}

// Decode one picture. Return 0 at the end, on a negative MPEG picture result
// or on a read error in the non-MPEG path. For 16-bit MPEG output the IPU
// converts the raw blocks in a second step. Using integer stores for the two
// DMA addresses there reverses two address calculations.
int func_0018A170(void) {
    int i = 0;
    if (D_00304F20->framesDecoded & 1) {
        i = D_00304F20->twoBuffers != 0;
    }
    unsigned int blocks = (D_00304F20->width >> 4) * (D_00304F20->height >> 4);
    sceIpuRestartDMA(&D_00304F20->ipuDma);
    if (D_00304F20->videoType == 0 || D_00304F20->videoType == 1) {
        if (D_00304F20->framesDecoded == 0) {
            ResetIpu();
        }
        if (D_00304F20->framesDecoded >= D_00304F20->frameCount) {
            StopIpuDma(0);
            return 0;
        }
    }
    if (D_00304F20->videoType == MOVIE_VIDEO_MPEG) {
        if (sceMpegIsEnd(&D_00304F20->decoder)) {
            return 0;
        }
        if (D_00304F20->format == 0x102 || D_00304F20->format == 0x103) {
            if (sceMpegGetPictureRAW8(&D_00304F20->decoder, D_00304F20->rawFrames[i], blocks) < 0) {
                return 0;
            }
            IpuDmaState state;
            sceIpuStopDMA(&state);
            *(volatile unsigned int *)DMA4_COUNT = blocks * 0x18;
            void *raw = (void *)D_00304F20->rawFrames[i];
            void *frame = (void *)D_00304F20->frames[i];
            *(void *volatile *)DMA4_ADDRESS = raw;
            *(volatile unsigned int *)DMA4_CONTROL = 0x101;
            *(volatile unsigned int *)DMA3_COUNT = blocks * 0x20;
            *(void *volatile *)DMA3_ADDRESS = frame;
            *(volatile unsigned int *)DMA3_CONTROL = 0x100;
            *(volatile unsigned int *)IPU_COMMAND = 0;
            sceIpuSync(IPU_SYNC_WAIT, 0);
            *(volatile unsigned int *)IPU_COMMAND = blocks | 0x7C000000;
            while (sceIpuSync(IPU_SYNC_POLL, 0)) {
                func_0026D330();
            }
            sceIpuRestartDMA(&state);
        } else {
            if (sceMpegGetPicture(&D_00304F20->decoder, D_00304F20->frames[i],
                                  D_00304F20->width * D_00304F20->height) < 0) {
                return 0;
            }
        }
    } else {
        unsigned int frame = D_00304F20->frames[i];
        int bits = MovieDecodedBits(D_00304F20->format);
        *(volatile unsigned int *)IPU_COMMAND = 0x40000000;
        func_0018A5E0(0);
        if (D_00304F20->readError) {
            goto failed;
        }
        unsigned int header = *(volatile unsigned int *)IPU_COMMAND;
        header = header >> 24 & 0xFF;
        *(volatile unsigned int *)IPU_COMMAND = 0x40000008;
        func_0018A5E0(0);
        if (D_00304F20->readError) {
            goto failed;
        }
        *(volatile unsigned int *)IPU_CONTROL = (header & 0xFB) << 16;
        *(volatile unsigned int *)IPU_COMMAND = (((header >> 2) & 1) << 24)
                                     | (bits == 16 ? 0x1C010000 : 0x14010000);
        while (blocks) {
            unsigned int count = blocks < 0x400 ? blocks : 0x3FF;
            func_0026ED68(DMA_FROM_IPU, (void *)frame, bits == 32 ? count * 64 : count * 32);
            func_0018A5E0(1);
            if (D_00304F20->readError) {
                goto failed;
            }
            blocks -= count;
            frame += count * 0x400;
        }
        *(volatile unsigned int *)IPU_COMMAND = 0x40000020;
        func_0018A5E0(0);
        if (D_00304F20->readError) {
            goto failed;
        }
    }
    sceIpuStopDMA(&D_00304F20->ipuDma);
    D_00304F20->framesDecoded++;
    return 1;
failed:
    sceIpuStopDMA(&D_00304F20->ipuDma);
    ResetIpu();
    return 0;
}

// Wait until the IPU is idle or has an error, or the player has a read error. If
// `output` is set, the end of the output transfer will do as well. If the IPU gets
// no input and stays busy for about 1000 polls, send it more. Without the assert,
// ee-gcc forms the control register's address again for the busy test.
void func_0018A5E0(int output) {
    while (!D_00304F20->readError) {
        if (*(volatile unsigned int *)IPU_CONTROL & IPU_ERROR) {
            GAME_ASSERT();
            return;
        }
        if (!(*(volatile unsigned int *)IPU_CONTROL & IPU_BUSY)) {
            return;
        }
        if (!(*(volatile unsigned int *)DMA4_CONTROL & DMA_BUSY)) {
            int polls = 0;
            while (*(volatile unsigned int *)IPU_CONTROL & IPU_BUSY) {
                if (polls++ > 1000) {
                    func_0018AAA8(0, 0, 0);
                    break;
                }
            }
        }
        if (output && !(*(volatile unsigned int *)DMA3_CONTROL & DMA_BUSY)) {
            return;
        }
    }
}

// Set the callbacks that take the picture data and one channel of the sound data.
void func_0018A6A8(int channel) {
    if (D_00304F20->videoType == MOVIE_VIDEO_MPEG) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 0, 0, func_0018A788, 0);
    } else {
        sceMpegAddStrCallback(&D_00304F20->decoder, 1, 0, func_0018A788, 0);
    }
    if (D_00304F20->audioType == MOVIE_AUDIO_PCM) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 2, channel, func_0018A8F8, 0);
    } else if (D_00304F20->audioType == MOVIE_AUDIO_ADPCM) {
        sceMpegAddStrCallback(&D_00304F20->decoder, 3, channel, func_0018A8F8, 0);
    } else if (D_00304F20->audioType == MOVIE_AUDIO_DATA) {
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
        memcpy(Uncached(D_00304F20->videoWrite), packet->data, packet->size - wrap);
        memcpy(Uncached(D_00304F20->videoRing), packet->data + (packet->size - wrap), wrap);
        D_00304F20->videoWrite = D_00304F20->videoRing + wrap;
    } else {
        memcpy(Uncached(D_00304F20->videoWrite), packet->data, packet->size);
        D_00304F20->videoWrite += packet->size;
    }
    return 1;
}

// The uncached address of the same memory, for an address without other flags.
inline void *UncachedAlias(char *p) {
    return (void *)((unsigned int)p | 0x20000000);
}

// Copy a packet into the sound ring, in two pieces if it passes the end. Return 0
// if it does not fit. Every packet begins with 4 bytes that are left out, and a
// PCM or ADPCM stream begins with a header, which can arrive in pieces.
// The compiler knows memcpy as a built-in function, which settles how it adds up
// the header's address. With a placeholder name three words differ.
int func_0018A8F8(MpegDecoder *, MpegPacket *packet, void *) {
    packet->size -= 4;
    packet->data += 4;
    if (D_00304F20->audioType != MOVIE_AUDIO_DATA
        && D_00304F20->audioHeaderHeld < (int)sizeof(MovieAudioHeader)) {
        int need = sizeof(MovieAudioHeader) - D_00304F20->audioHeaderHeld;
        if (packet->size > need) {
            memcpy((char *)&D_00304F20->audioHeader + D_00304F20->audioHeaderHeld,
                   packet->data, need);
            packet->data += sizeof(MovieAudioHeader) - D_00304F20->audioHeaderHeld;
            packet->size -= sizeof(MovieAudioHeader) - D_00304F20->audioHeaderHeld;
            D_00304F20->audioHeaderHeld = sizeof(MovieAudioHeader);
        } else {
            memcpy((char *)&D_00304F20->audioHeader + D_00304F20->audioHeaderHeld,
                   packet->data, packet->size);
            D_00304F20->audioHeaderHeld += packet->size;
            packet->size = 0;
        }
    }
    if ((unsigned int)(D_00304F20->audioHeld + packet->size)
        > (unsigned int)D_00304F20->audioRingSize) {
        D_00304F20->audioFull = 1;
        return 0;
    }
    int position = (D_00304F20->audioRead + D_00304F20->audioHeld) % D_00304F20->audioRingSize;
    int wrap = position + packet->size - D_00304F20->audioRingSize;
    if (wrap > 0) {
        memcpy(UncachedAlias(D_00304F20->audioRing + position), packet->data, packet->size - wrap);
        memcpy(UncachedAlias(D_00304F20->audioRing), packet->data + (packet->size - wrap), wrap);
    } else {
        memcpy(UncachedAlias(D_00304F20->audioRing + position), packet->data, packet->size);
    }
    D_00304F20->audioHeld += packet->size;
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
            if (D_00304F20->audioType == MOVIE_AUDIO_PCM) {
                D_00304F20->audioHeld %= 1024;
            } else if (D_00304F20->audioType == MOVIE_AUDIO_ADPCM) {
                D_00304F20->audioHeld %= D_00304F20->audioHeader.unk14
                                       * D_00304F20->audioHeader.unk10;
            } else if (D_00304F20->audioType == MOVIE_AUDIO_DATA) {
                D_00304F20->audioHeld %= 512;
            }
        } else {
            break;
        }
    }
    D_00304F20->inputLeft -= used;
    return used;
}
