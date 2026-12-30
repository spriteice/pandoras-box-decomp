#ifndef GAME_SOUNDBANK_H
#define GAME_SOUNDBANK_H

#include "game/serverManager.h"
#include "game/soundEmitter.h"

// The sound server. A bank joins its list once func_00173090 has asked for all its
// sounds, or at once if the load failed.
struct Class_002BE470 : Class_002BFC10 {
    char pad48[4];                  // 0x48
    ServerNodeHead banks;           // 0x4C
    ServerNodeHead driverFiles;     // 0x54
    char pad5C[8];                  // 0x5C

    Class_002BE470(const ServerRecord *record);
};

const int SOUND_BANK_NAME_SIZE = 24;

struct SoundBankRecord {
    char name[SOUND_BANK_NAME_SIZE]; // 0x0
    unsigned int unk18;             // 0x18

    // The bank constructor adds the scaled index to the file address
    // before skipping the header to reach the name.
    const char *Name() const {
        return name;
    }
};

// The records are followed by the data for the driver.
struct SoundBankFile : ItemHeader {
    int count;                      // 0x4
    SoundBankRecord records[1];     // 0x8  `count` of them
};

struct SoundBankData {
    char pad0[8];                   // 0x0
    int offset;                     // 0x8  of a SoundBankInfo, from here
};

struct SoundBankInfo {
    char pad0[0x2C];                // 0x0
    int unk2C;                      // 0x2C
};

// Sent to the driver to load a bank.
struct SoundBankRequest {
    char name[16];                  // 0x0
    const SoundBankData *data;      // 0x10
    int unk14;                      // 0x14  unk2C of the SoundBankInfo
};

enum SoundBankState {
    SOUND_BANK_LOADING = 1,
    SOUND_BANK_HAS_HANDLE = 2,
    SOUND_BANK_RESOLVING = 3,       // asking the driver for each sound's id
    SOUND_BANK_READY = 4,           // all id requests sent
    SOUND_BANK_FAILED = 5
};

struct SoundBank : ItemHeader, ServerItemLink {
    char name[SOUND_BANK_NAME_SIZE]; // 0xC
    int handle;                     // 0x24  from the driver, 0 if the load failed
    int count;                      // 0x28
    Sound *sounds;                  // 0x2C
    Class_002BE470 *owner;          // 0x30
    SoundBankState state;           // 0x34

    SoundBank(const char *name, const SoundBankFile *file, Class_002BE470 *owner);
    ~SoundBank();
    Sound *SoundAt(int index);
};

// The loop condition of func_00173090 shows an item pointer in place of the link.
struct SoundBankIterator {
    RenderLink *head;               // 0x0
    SoundBank *current;             // 0x4

    static SoundBank *FromLink(RenderLink *link) {
        return static_cast<SoundBank *>(static_cast<ServerItemLink *>(link));
    }

    SoundBankIterator(RenderLink *list) {
        head = list;
        current = FromLink(list->next);
    }

    bool More() const {
        return static_cast<RenderLink *>(current) != head;
    }

    void Advance() {
        current = FromLink(current->next);
    }

    SoundBank *Get() const {
        return current;
    }
};

// The sound server keeps kind 4 files in a separate list from the banks.
struct SoundDriverFile : ItemHeader, ServerItemLink {
    char name[SOUND_BANK_NAME_SIZE]; // 0xC
    int index;                      // 0x24  from the driver, -1 until loaded

    SoundDriverFile(const WadEntry *entry, const ItemHeader *file);
    ~SoundDriverFile();
};

struct DriverFileStatus;

// func_001742D0 uses the same file slot for banks and for kind 4.
extern const ItemHeader *D_0029C388;
extern int D_0029C38C;              // the file is freed after use
extern const SoundBankData *D_0029C390;
extern int D_0029C394;              // next sound to request, -1 when no bank is resolving
extern DriverFileStatus *D_0029C398; // in the status block
extern int D_0029C39C;              // the lowest nonzero values seen in the status block
extern int D_0029C3A0;
extern int D_0029C3A8;              // first reply to command 0x1A, which nothing reads
// The second reply. func_00173D50 compares it with the number that was sent last at the
// end of an update.
extern int D_0029C3B0;
extern int D_0029C804;              // files held in the slot
extern ServerNodeHead D_002FD8C8;   // banks being loaded

extern "C" void func_00172CC8(const ItemHeader *file, int freeAfter);
extern "C" void func_00172D08(void);
extern "C" void func_00172D50(int value, long user);
extern "C" void func_00172D60(int handle, long user);
extern "C" void func_00173090(void);
extern "C" void func_00173398(int index, long user);
extern "C" void func_001733C0(void);
extern "C" void func_001733D8(void);
extern "C" void func_00173480(int result, long user);
extern "C" void func_00173490(int result, long user);

#endif
