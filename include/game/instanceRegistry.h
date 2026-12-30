#ifndef GAME_INSTANCEREGISTRY_H
#define GAME_INSTANCEREGISTRY_H

struct Class_002BEAD8;

// Makes and releases the instances of one type, by number. The rest of the class is
// still in assembly. It derives from Class_002BEBC0, which holds the two words.
struct Class_002BEA98 {
    void *unk0;                     // 0x0  the object itself at first, probably a link
    void *unk4;                     // 0x4  the same

    virtual ~Class_002BEA98();
    // Drop one use of an instance. The last one removes it.
    virtual void Slot2(Class_002BEAD8 *instance) = 0;
};

#endif
