#ifndef GAME_CLASS_002C03A8_H
#define GAME_CLASS_002C03A8_H

// A stream that settings save to or load from. The table shows two pure virtuals after
// the destructor.
struct Class_002C03A8 {
    int unk0;                      // 0x0  probably not 0 when saving

    virtual ~Class_002C03A8();
    // Move bytes between the data and the stream.
    virtual void Slot2(void *data, unsigned int size) = 0;
    virtual void Slot3() = 0;
};

#endif
