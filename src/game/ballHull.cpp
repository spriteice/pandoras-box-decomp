#include "game/ballHull.h"

// Copy the file. The debug data comes in a file of its own.
BallHullHeader::BallHullHeader(const BallHullFile *file) {
    tag = BALL_HULL_TYPE;
    GAME_ASSERT();
    unk8 = 0;
    headers = 0;
    func_0011EA98(D_0029BCF8, file->unk30);
    hull = (BallHullFile *)AllocateAligned(file->size, sizeof(Vector));
    func_00289294(hull, file, file->size);
    debug = 0;
}

// Make an item from a header, with the shape that its file describes.
extern "C" BallHullItem *func_00138E78(BallHullHeader *header) {
    BallHullItem *item = new BallHullItem(header);
    item->shape = new Class_002BDC50(header, item);
    return item;
}

// Copy the debug data for the hull.
void BallHullHeader::func_00138F78(const BallHullDebug *file) {
    debug = (BallHullDebug *)AllocateAligned(file->size, sizeof(Vector));
    func_00289294(debug, file, file->size);
}

// Turn the file's offsets into pointers and allocate the working arrays.
Class_002BDC50::Class_002BDC50(BallHullHeader *header, LinkedItem *owner) : Class_002BDD10(owner) {
    GAME_ASSERT();
    BallHullFile *file = header->hull;
    unk30 = file->unk2C;
    unk3C = file->unk14;
    unk38 = file->unk4;
    Vector v;
    PackFloats(v.q, file->unk1C.x, file->unk1C.y, file->unk1C.z, file->unk1C.w);
    unk10 = v;
    unk34 = header->debug;
    unk40 = file->unk18;
    unk44 = file->unk34;
    unk48 = file->unk38;
    unk4C = file->At(file->offset3C);
    unk50 = file->At(file->offset40);
    unk54 = file->At(file->offset44);
    unk58 = file->At(file->offset48);
    unk5C = file->At(file->offset4C);
    unk60 = (unsigned char *)file->At(file->offset50);
    unk64 = file->At(file->offset54);
    unk68 = file->At(file->offset58);
    unk6C = file->At(file->offset5C);
    unk70 = file->At(file->offset60);
    unk74 = file->At(file->offset64);

    unsigned int sum = 0;
    for (unsigned int i = 0; i < unk40; i++) {
        sum += unk60[i];
    }
    unk90 = 0xFFFFFFFF;
    unk80 = 0;
    unk78 = (unk40 ? 2 : 0) | (unk3C ? 1 : 0);
    if (unk3C) {
        unk88 = (Vector *)AllocateAligned(unk3C * sizeof(Vector), sizeof(Vector));
    } else {
        unk88 = 0;
    }
    if (sum) {
        unk8C = (Vector *)AllocateAligned(sum * sizeof(Vector), sizeof(Vector));
    } else {
        unk8C = 0;
    }
}
