#ifndef GAME_CLASS_002C03A8_H
#define GAME_CLASS_002C03A8_H

// A stream that settings save to or load from. The table shows two pure virtuals after
// the destructor.
struct Class_002C03A8 {
    int saving;                    // 0x0  probably nonzero to save, zero to load

    Class_002C03A8(int save) {
        saving = save;
    }
    virtual ~Class_002C03A8();
    // Move bytes between the data and the stream.
    virtual void Transfer(void *data, unsigned int size) = 0;
    virtual unsigned char PeekByte() = 0;
};

#endif
