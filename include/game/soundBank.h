#ifndef GAME_SOUNDBANK_H
#define GAME_SOUNDBANK_H

#include "game/serverManager.h"
#include "game/soundEmitter.h"

// Each of the server's three lists has its own implicit constructor out of line.
struct SoundBankList : ServerNodeHead {};

struct SoundDriverFileList : ServerNodeHead {};

// Every sound the server has made, in separate nodes from the pool of list nodes.
struct PlayingSoundList : ServerItemList {
    ~PlayingSoundList() {
        Clear();
    }
};

// The sound server. A bank joins its list once func_00173090 has asked for all its
// sounds, or at once if the load failed. The items it updates are playing sounds.
struct Class_002BE470 : Class_002BFC10 {
    Pool *pool;                     // 0x48  of PlayingSound
    SoundBankList banks;            // 0x4C
    SoundDriverFileList driverFiles; // 0x54
    PlayingSoundList sounds;        // 0x5C

    Class_002BE470(const ServerRecord *record);
    virtual ~Class_002BE470();
    virtual void Slot3();
    virtual ItemHeader *Slot10(WadEntry *entry, const ItemHeader *data);
    virtual ServerItem *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *item);
    virtual int Slot24(Class_002C0978 *item);
    virtual int Slot25(Class_002C0978 *item);
    // Apply Slot24 to every active sound without unlinking it.
    void func_00173E30();
};

// The manager of the sound servers.
struct Class_002BE390 : Class_002C3040 {
    Class_002BE390(const ServerGroupRecord *record) : Class_002C3040(record) {}
    virtual Class_002C0978 *Slot19(ItemHeader *header);
    virtual void Slot21(Class_002C0978 *server);
    virtual int Slot23(Class_002C0978 *server);
    virtual int Slot24(Class_002C0978 *server);
};

// The sound group. Its default manager is a Class_002BE390.
struct Class_002BE2D0 : Class_002C2F80 {
    Class_002BE2D0(const ServerGroupRecord *record);
    virtual ~Class_002BE2D0();
    virtual void Slot3();
    virtual void Slot12();
    virtual void Slot13();
    virtual Class_002C3040 *Slot22();
};

// Sent to the driver to start a sound.
struct SoundStartRequest {
    SoundDriverParams params;       // 0x0
    SoundId id;                     // 0x18
    unsigned int flags;             // 0x1C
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

struct SoundDriverFileIterator {
    RenderLink *head;               // 0x0
    SoundDriverFile *current;       // 0x4

    static SoundDriverFile *FromLink(RenderLink *link) {
        return static_cast<SoundDriverFile *>(static_cast<ServerItemLink *>(link));
    }

    SoundDriverFileIterator(RenderLink *list) {
        head = list;
        current = FromLink(list->next);
    }

    bool More() const {
        return static_cast<RenderLink *>(current) != head;
    }

    void Advance() {
        current = FromLink(current->next);
    }

    SoundDriverFile *Get() const {
        return current;
    }
};

// Inferred from the order of the mode names after the volume scale indices.
enum SoundMode {
    SOUND_MODE_SURROUND = 0,
    SOUND_MODE_MONO = 1,
    SOUND_MODE_STEREO = 2
};

enum SoundFadeState {
    SOUND_FADE_NONE = 0,
    SOUND_FADE_OUT = 1,
    SOUND_FADE_OUT_DONE = 2,
    SOUND_FADE_IN = 3
};

// Slot 3 counts time up on a fade out and down on a fade in.
// func_00175148 can reverse a fade without resetting the time.
struct SoundFade {
    SoundFadeState state;           // 0x0
    float time;                     // 0x4
    float duration;                 // 0x8
};

// Only the first 15 levels go to the driver as group volumes.
const int SOUND_FADE_COUNT = 15;

struct DriverFileStatus;

// Slot10 uses the same file slot for banks and for kind 4.
extern const ItemHeader *D_0029C388;
extern int D_0029C38C;              // the file is freed after use
extern const SoundBankData *D_0029C390;
extern int D_0029C394;              // next sound to request, -1 when no bank is resolving
extern DriverFileStatus *D_0029C398; // in the status block
extern int D_0029C39C;              // the lowest nonzero values seen in the status block
extern int D_0029C3A0;
extern unsigned int D_0029C3A4;     // zero before the first update, then cycles from 1 to 0xFF
extern int D_0029C3A8;              // reply to the opening 0x1A, cleared by the closing reply
extern int D_0029C3AC;              // update number sent with the last closing 0x1A
extern int D_0029C3B0;              // last result returned for a closing 0x1A
extern int D_0029C3B4;              // sounds skipped in this update because they wait for a reply
extern short D_0029C448;            // sound mode checked against the last one sent each update
extern int D_0029C44C;              // last mode sent to the driver, initially -1
extern int D_0029C48C;              // set on every volume scale write, cleared by the group update
extern const char *D_0029C490;      // "/System/Sound", where the settings are listed
extern int soundUnderwaterVolumeScale;
extern int soundUnderwaterPitchOffset;
extern int soundUnderwaterMusicVolScale;
extern float soundUnderwaterTweenTime;
extern float soundMicMaxDistance;
extern float soundMicBoomRatio;
extern int D_0029C804;              // files held in the slot
extern SoundBankList D_002FD8C8;    // banks being loaded
extern Class_002BE2D0 *D_0029C4AC;  // the movie player calls the group's Slot3 directly
extern unsigned int D_0029C4B0;     // bits set at the end of a fade out, cleared on fade in
extern SoundFade D_003049B0[SOUND_FADE_COUNT];
extern float D_0029C450[SOUND_FADE_COUNT]; // default fade durations
// The menu sets scale 0 for music and 1 for sound. Groups 1 and 9 use the
// music scale. The other 13 use the sound scale. Slot 3 skips base reverb.
extern int D_00334F20[3];
extern int D_0029C3F8[SOUND_GROUP_COUNT];
extern int D_00334F30[5];           // replies to commands 0x42 (0 and 1), 0x41, 0x4A and 0x4B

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
extern "C" void func_001746D8(int mode);
extern "C" int func_00174728(int index);
extern "C" void func_00174740(int index, int scale);
extern "C" void func_00174768(void);
extern "C" void func_00174D10(int result, long user);
// Fade out the groups in the mask and bring the rest back.
// A zero fadeOut reverses the selection.
extern "C" void func_00175148(int fadeOut, int mask);
// Which of the groups in the mask have faded out.
extern "C" unsigned int func_00175258(unsigned int mask);

#endif
