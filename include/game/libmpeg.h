#ifndef GAME_LIBMPEG_H
#define GAME_LIBMPEG_H

// The library's decoder object. Its size is a guess from the first field that
// the player has of its own.
struct MpegDecoder {
    char pad0[0x48];                // 0x0
};

// What the demultiplexer gives a stream callback. sceMpegDemuxPssRing builds it
// in a slot of 0x20 bytes.
struct MpegPacket {
    int unk0;                       // 0x0
    void *unk4;                     // 0x4
    char *data;                     // 0x8
    int size;                       // 0xC
    long unk10;                     // 0x10
    long unk18;                     // 0x18
};

// Called for an event of the decoder, and for a packet of a stream.
typedef int (*MpegCallback)(MpegDecoder *decoder, void *data, void *user);
typedef int (*MpegStreamCallback)(MpegDecoder *decoder, MpegPacket *packet, void *user);

// Sony's MPEG library (libmpeg), placed in the library region by
// tools/libid.py (docs/libraries.md).
extern "C" {
// Only returns 1. By its place in the library it probably ends the decoder's use.
int func_0026FE50(MpegDecoder *decoder);
void sceMpegInit(void);
int sceMpegCreate(MpegDecoder *decoder, void *work, int size);
// Decode a picture, as pixels or as raw blocks. A negative result is an error. Both
// store the last argument in the same field. The player passes the number of pixels
// to the first one and the number of blocks to the second one.
int sceMpegGetPicture(MpegDecoder *decoder, unsigned int picture, int blocks);
int sceMpegGetPictureRAW8(MpegDecoder *decoder, unsigned int picture, int blocks);
int sceMpegIsEnd(MpegDecoder *decoder);
int sceMpegReset(MpegDecoder *decoder);
MpegCallback sceMpegAddCallback(MpegDecoder *decoder, int type, MpegCallback callback, void *user);
MpegStreamCallback sceMpegAddStrCallback(MpegDecoder *decoder, int type, int channel,
                                         MpegStreamCallback callback, void *user);
int sceMpegDemuxPss(MpegDecoder *decoder, char *source, int count);
}

#endif
