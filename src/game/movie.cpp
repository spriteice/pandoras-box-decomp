#include "game/movie.h"
#include "game/frame.h"
#include "game/libkernl.h"
#include "game/snd.h"
#include "game/pad.h"
#include "game/serverContext.h"
#include "game/soundBank.h"
#include "game/unknown.h"
#include "game/vid.h"

const int MOVIE_SOUND_BUFFER_SIZE = 0x4000;
const int MOVIE_SOUND_STEP = 0x400;
const int MOVIE_SOUND_ADDRESS_MASK = 0xFFFFFF;

const int SMPD_MOVIE = 0x1C;
const unsigned int MOVIE_HEAP_SIZE = 0x31E418;
const unsigned int MOVIE_HEAP_ENTRIES = 0x40;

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

// Called while the player waits: poll the reader and feed the player.
void func_00188B80(void *) {
    D_002FDE10.Poll();
    func_00189B78();
}

// Prepare a movie: end the current one, make its heap, open its file and
// install func_00189020. Playback waits for func_00188E80. Two padded labels
// show the asserts, the end of the test for the dot and the end of the loop's
// body. The second assert must follow the assignment.
void func_00188CA0(const char *name, Heap *heap, int channelMask, int arg3) {
    if (D_0029C838) {
        func_00188F20();
    }
    strcpy(D_00304D10.name, name);
    char *dot = func_00289624(D_00304D10.name, '.');
    GAME_ASSERT();
    if (dot) {
        *dot = 0;
    }
    for (unsigned int i = 0; i < MOVIE_MASK_COUNT; i++) {
        if (!func_0028D270(D_00304D10.name, D_0029C858[i].name)) {
            channelMask = D_0029C858[i].mask;
            GAME_ASSERT();
            break;
        }
    }
    D_00304D10.channelMask = channelMask;
    D_00304D10.unk88 = 1;
    D_00304D10.unk84 = 0;
    D_00304D10.soundChannel = 0;
    D_00304D10.heap = heap;
    D_00304D10.start = 0;
    func_0013E158(heap);
    D_00304DBC = AllocateAligned(MOVIE_HEAP_SIZE, 8);
    D_00304DB8 = func_0013D710(D_00304DBC, MOVIE_HEAP_SIZE, "mpeg", MOVIE_HEAP_ENTRIES);
    func_0013E158(D_00304DB8);
    D_0029C850 = 0x20;
    if (arg3) {
        D_0029C850 = 0xA0;
    }
    D_002FDE10.Open(D_00304D10.name, D_0029C850);
    func_0013E180();
    func_0013E180();
    func_00179EF0(func_00189020);
    D_0029C838 = 1;
}

// Start playback of the prepared movie.
void func_00188E80(int arg) {
    D_0029C870 = arg;
    D_00304D10.start = 1;
    D_0029C840 = 0;
    func_0026C980(SMPD, SMPD_MOVIE, 1, 0, 0, 0, 0);
}

// Whether the prepared movie waits for func_00188E80.
int func_00188ED8(void) {
    return D_0029C838 == 10;
}

// Whether there is no movie.
int func_00188EF0(void) {
    return D_0029C838 == 0;
}

// Choose whether releasing a button may end the movie.
void func_00188F00(int arg) {
    D_0029C83C = arg;
}

// Whether releasing the triangle button ended the movie. Clears the answer.
int func_00188F10(void) {
    int ended = D_0029C840;
    D_0029C840 = 0;
    return ended;
}

// End the movie, undoing the steps it has taken in reverse order.
void func_00188F20(void) {
    switch (D_0029C838) {
    case 11:
        func_00175148(0, D_00304D10.channelMask);
    case 10:
    case 9:
    case 8:
    case 7:
    case 6:
    case 5:
        func_00189B98();
        func_00188478();
        func_0026CEF8();
    case 4:
    case 3:
    case 2:
    case 1:
        D_002FDE10.Close();
        func_0013D8A0(D_00304DB8);
        func_0013DB98(D_00304DBC);
        func_00179EF0(0);
    }
    D_0029C838 = 0;
    func_0026C980(SMPD, SMPD_MOVIE, 0, 0, 0, 0, 0);
}

// Play the movie one step at a time, called after each frame flip. The first ten
// steps open the file and fill the buffers. One that lacks data is tried again, in
// the next call or, if D_0029C870 is set, in the same one. The last step plays until
// the end. The first 15 pictures after the start ignore the buttons, if those may
// end the movie at all.
// Every assert is needed for the match. Padded labels show those after
// the test for the extension and in steps 4, 8 and the play loop, and the one after
// the first store of the mode. The others show in the instruction order or, after
// the store of unk84, in the delay slots.
void func_00189020(void) {
    func_0013E158(D_00304DB8);
    do {
        D_002FDE10.Poll();
        switch (D_0029C838) {
        case 1:
            if (D_002FDE10.file.handle == FILE_OPEN_PENDING) {
                break;
            }
            D_0029C838 = 2;
        case 2: {
            char *extension = func_00289624(D_002FDE10.file.Name(), '.');
            GAME_ASSERT();
            if (!func_0028D2F0(extension, ".m2", 3)) {
                D_00304D10.container = MOVIE_CONTAINER_NONE;
                D_00304D10.soundType = MOVIE_AUDIO_NONE;
                D_00304D10.videoType = MOVIE_VIDEO_MPEG;
            } else if (!func_0028D2F0(extension, ".ps", 3)) {
                D_00304D10.container = MOVIE_CONTAINER_PSS;
                D_00304D10.soundType = MOVIE_AUDIO_PCM;
                D_00304D10.videoType = MOVIE_VIDEO_MPEG;
                GAME_ASSERT();
            }
            if (D_0029C850 & 0x80) {
                if (extension[3] != 'W' && extension[3] != '2') {
                    D_00304D10.unk84 = 2;
                    GAME_ASSERT();
                }
            }
            D_0029C838 = 3;
        }
        case 3:
            if (!D_002FDE10.Full()) {
                break;
            }
            D_0029C838 = 4;
        case 4:
            func_0026ECD8();
            func_0026CAD8(D_0032F1A0, D_00331074, D_0032F1AC, D_0033382C << 5);
            func_001898C0();
            func_00189958(&D_00304DC8, D_00304D10.container, D_00304D10.videoType,
                          D_00304D10.soundType, D_00304D10.soundChannel, func_00188838,
                          func_00188848, D_00304D10.name, 0, D_0030A314, 0x100);
            GAME_ASSERT();
            func_0026D318(func_00188B80, &D_00304DC8);
            func_001882E8(D_00304D10.soundType, &D_00304DC8.audioHeader);
            D_0029C838 = 5;
        case 5:
            if (!D_002FDE10.Full()) {
                break;
            }
            D_0029C838 = 6;
        case 6:
            if (!func_001899E0(&D_00304DC4, D_0030A310)) {
                func_0028A0C8("unexpected MPEG error???");
                goto done;
            }
            D_0029C838 = 7;
            break;
        case 7:
            if (!D_002FDE10.Full()) {
                break;
            }
            D_0029C838 = 8;
        case 8:
            if (!func_001899E0(&D_00304DC0, D_0030A310)) {
                goto done;
            }
            GAME_ASSERT();
            D_0029C838 = 9;
        case 9:
            if (!D_002FDE10.Full()) {
                break;
            }
            D_0029C838 = 10;
        case 10: {
            if (!D_00304D10.start) {
                break;
            }
            Class_002C2F80 *group = static_cast<Class_002C2F80 *>(D_0032E848[12]);
            func_0014EF60(group->ServerAt(group->defaultIndex), 0, 0);
            func_00175148(1, D_00304D10.channelMask);
            D_0029C838 = 11;
            break;
        }
        case 11: {
            int countdown;
            if (D_00331078 == DISPLAY_480P) {
                D_00304D10.unk80 = 3;
                GAME_ASSERT();
            } else {
                D_00304D10.unk80 = 1;
            }
            func_0026CAD8(D_0032F1A0, D_00331074, D_0032F1AC, D_0033382C << 5);
            func_0026CB08(D_00304D10.unk80, D_00304D10.unk88);
            func_0026CC80(D_00304DC8.width, D_00304DC8.height, D_00304D10.unk84, D_0030A310);
            func_0026CDB8(D_00304DC4);
            while (!func_00189B00() && !func_001883C8()) {
                func_00189B78();
                func_00189A88(func_00188380, 0);
            }
            if (D_00304D10.unk84 == 2) {
                func_00140AB8();
            }
            func_0017A1D0(-1);
            countdown = 15;
            func_0026CB90();
            func_0026CE30();
            func_00188408();
            while (!func_00189B00()) {
                D_002FDE10.Poll();
                if (D_0029C83C && --countdown < 0) {
                    if (D_002FD9C0[0].Released(PAD_CROSS) || D_002FD9C0[0].Released(PAD_CIRCLE)
                        || D_002FD9C0[0].Released(PAD_SQUARE)
                        || D_002FD9C0[0].Released(PAD_TRIANGLE)) {
                        if (D_002FD9C0[0].Released(PAD_TRIANGLE)) {
                            D_0029C840 = 1;
                        }
                        break;
                    }
                }
                if (D_0029BE50->unk278 == 2) {
                    break;
                }
                func_0026CDB8(D_00304DC0);
                func_0017C398();
                D_0029C4AC->Slot3();
                if (func_0021FEF8()) {
                    break;
                }
                if (!func_001899E0(&D_00304DC0, D_0030A310)) {
                    goto done;
                }
                func_00189A88(func_00188380, 0);
                GAME_ASSERT();
            }
            func_0026CDB8(D_00304DC0);
        done:
            while (!func_0026CE98()) {
                func_00189A88(func_00188380, 0);
            }
            func_00189B98();
            func_00188478();
            func_0026CEF8();
            D_0029C870 = 0;
            GAME_ASSERT();
            if (D_00331078 == DISPLAY_480P) {
                func_001830D8(&D_002FD938, 0);
            } else {
                func_001830D8(&D_002FD900, 0);
            }
            func_0017A1D0(-1);
            func_00140C28();
            vid::Flip();
            func_00175148(0, D_00304D10.channelMask);
            func_0013E180();
            func_00188F20();
            return;
        }
        }
    } while (D_0029C870);
    func_0013E180();
}
