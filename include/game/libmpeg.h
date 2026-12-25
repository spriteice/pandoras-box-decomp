#ifndef GAME_LIBMPEG_H
#define GAME_LIBMPEG_H

// The library's decoder object. Its size is a guess from the first field that
// the player has of its own.
struct MpegDecoder {
    char pad0[0x48];                // 0x0
};

// What the demultiplexer gives a stream callback. The size is a guess. The frame
// of func_0018AC20 allows 0x14 to 0x20 bytes.
struct MpegPacket {
    char pad0[8];                   // 0x0
    char *data;                     // 0x8
    int size;                       // 0xC
    char pad10[0x10];               // 0x10
};

// Sony's MPEG library (libmpeg), placed in the library region by
// tools/libid.py (docs/libraries.md).
extern "C" {
// Only returns 1. By its place in the library it probably ends the decoder's use.
int func_0026FE50(MpegDecoder *decoder);
int sceMpegDemuxPss(MpegDecoder *decoder, char *source, int count);
}

#endif
