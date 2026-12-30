#ifndef GAME_SOUNDEMITTER_H
#define GAME_SOUNDEMITTER_H

#include "game/libc.h"
#include "game/serverContext.h"

const unsigned int SOUND_TYPE = 0x18;
const unsigned int SOUND_EMITTER_TYPE = 0x1A;
const int EMITTER_SOUND_COUNT = 4;
const int EMITTER_NAME_SIZE = 24;
const int EMITTER_BIND_COUNT = 9;
const int SOUND_GROUP_COUNT = 16;
const int SOUND_GROUP_BASE_REVERB = 15;
const int SOUND_SCALE_ONE = 0x400;
const int REVERB_PRESET_COUNT = 8;
const unsigned int EMITTER_REGISTER_BY_NAME = 2;
const unsigned int EMITTER_PLAY_WHEN_SILENT = 4;
const unsigned int EMITTER_RESTART = 0x20;
const unsigned int EMITTER_BOUND = 0x800;

struct SoundGroupSettings {
    int scale;                      // 0x0
    int offset;                     // 0x4
};

extern SoundGroupSettings D_003053F0[SOUND_GROUP_COUNT];
extern "C" void func_00170300(int mask, int scale, int offset);

extern "C" const char D_002B13D8[];
extern "C" const char D_002B25E0[];

const unsigned int SOUND_PAUSED = 0x1000;
const unsigned int SOUND_RESTART = 0x2000;
const unsigned int SOUND_PLAY_WHEN_SILENT = 0x4000;
const unsigned int SOUND_HANDLE_PENDING = ~0U;
const unsigned int SOUND_ID_INVALID = ~0U;

enum SoundState {
    SOUND_IDLE = 0,
    SOUND_START = 1,
    SOUND_PLAYING = 2,
    SOUND_STOP = 3,
    SOUND_STOPPING = 4
};

// Bits 0 to 3 select a bank slot, 4 to 15 identify the bank in that slot,
// 16 to 26 take the low 11 bits of the bank record's last word,
// and 28 to 31 select the volume group.
struct SoundId {
    unsigned int value;             // 0x0

    bool Equals(const SoundId &other) const {
        return value == other.value;
    }

    // Bit 27 keeps the restart flag set after playback begins.
    bool Loops() const {
        return (value >> 27) & 1;
    }
};

const unsigned int SOUND_BANK_KIND = 0;
const unsigned int SOUND_KIND = 1;
const unsigned int SOUND_REFERENCE_KIND = 2;
const unsigned int SOUND_DRIVER_FILE_KIND = 4;

// The tag has type 0x18. Kind 1 is a sound in a bank.
struct Sound : ItemHeader {
    SoundId id;                     // 0x4

    Sound(unsigned int kind = SOUND_KIND);
};

// A copy of a name cut to 23 characters.
struct SoundName {
    char text[EMITTER_NAME_SIZE];

    SoundName(const char *name) {
        func_00289D38(text, name, sizeof(text));
        text[sizeof(text) - 1] = 0;
    }
};

// Kind 2 finds its sound by hash. func_00173570 caches the result.
struct SoundReference : Sound {
    unsigned int hash;              // 0x8  of the name
    Sound *sound;                   // 0xC  null until found

    SoundReference(const char *name);

    // For a caller that has the hash already.
    SoundReference(unsigned int hash) : Sound(SOUND_REFERENCE_KIND) {
        this->hash = hash;
        sound = 0;
    }
};

// The written constructor makes the compiler emit SoundLink's implicit one.
struct SoundLinkBase : RenderLink {
    SoundLinkBase() {
        next = 0;
        prev = 0;
    }
};

// The emitter uses a second link, separate from the server's at 0x8.
struct SoundLink : SoundLinkBase {};

// Cleared and sent to the driver as one block. The emitter's update computes
// the values and sets a dirty bit for each one that changes.
struct SoundDriverParams {
    unsigned int handle;            // 0x0
    signed char unk4[4];            // 0x4
    short volume[2];                // 0x8  up to SOUND_SCALE_ONE
    short angle[2];                 // 0xC  in degrees, 0 to 359
    short unk10;                    // 0x10  includes the offset of the sound's group
    short unk12;                    // 0x12
    unsigned int dirty;             // 0x14
};

struct PlayingSound : ServerItemBase, SoundLink {
    signed char state;              // 0x18  one of SoundState
    unsigned char waiting;          // 0x19  update number (1 to 255) until func_001738D8 clears it
    unsigned short soundFlags;      // 0x1A
    SoundId id;                     // 0x1C
    SoundDriverParams params;       // 0x20

    PlayingSound(const Sound *sound);
    ~PlayingSound();

    void *operator new(unsigned int, void *memory) {
        return memory;
    }

    // The server returns the sound to its pool.
    void operator delete(void *) {}

    // The server slots take ServerItem pointers. The two types share
    // ServerItemBase, but a playing sound has its second link at 0x10,
    // where ServerItem has the magic. So it cannot derive from ServerItem.
    static PlayingSound *FromItem(ServerItem *item) {
        return reinterpret_cast<PlayingSound *>(item);
    }

    ServerItem *AsItem() {
        return reinterpret_cast<ServerItem *>(this);
    }

    // Cancel any restart even if the sound is already stopping or idle.
    void Stop() {
        if (state != SOUND_STOPPING && state != SOUND_IDLE) {
            state = SOUND_STOP;
        }
        soundFlags &= ~SOUND_RESTART;
    }
};

// The cursor has the type of the sounds' own link. With a plain link
// func_00171008 keeps it on the stack instead of in a register.
struct PlayingSoundIterator {
    RenderLink *head;               // 0x0
    SoundLink *current;             // 0x4

    PlayingSoundIterator(RenderLink *list) {
        head = list;
        current = static_cast<SoundLink *>(list->next);
    }

    bool Done() const {
        return current == head;
    }

    void Advance() {
        current = static_cast<SoundLink *>(current->next);
    }

    PlayingSound *Get() const {
        return static_cast<PlayingSound *>(current);
    }
};

// Mark the sound for a start in the next update, unless its id is stale.
extern "C" void func_00173718(PlayingSound *playing);
extern "C" void func_00173778(PlayingSound *playing, SoundId id);
extern "C" void func_00173798(PlayingSound *playing, const Sound *sound);
// If there is a handle, queue an immediate stop and forget it.
extern "C" void func_001737F8(PlayingSound *playing);
// Set or clear SOUND_PAUSED and tell the driver.
extern "C" void func_00173848(PlayingSound *playing);
extern "C" void func_00173890(PlayingSound *playing);

struct Class_002BE1F0;
struct SoundEmitter;

// Find a sound by the hash of its name, or make a reference that
// looks for it when it is needed.
extern "C" Sound *func_00175268(unsigned int hash);
extern "C" Sound *func_001752E8(const char *name);
extern "C" void func_00172B20(SoundEmitter *emitter);

// Each copy moves these nine words as one block.
struct SoundSettings {
    int requestedSound;             // 0x0  one-based, zero for none
    int scale;                      // 0x4
    int unk8;                       // 0x8
    int unkC;                       // 0xC
    int unk10[4];                   // 0x10  the update sends the low byte of each
    int unk20;                      // 0x20
};

// A whole-block assignment copies the last 16 bytes as a group. A shared
// Copy method forms two extra pointers in the instance constructor.
struct SoundEmitterParams {
    SoundSettings settings;         // 0x0
    unsigned char type;             // 0x24
    unsigned char unk25;            // 0x25
    unsigned short flags;           // 0x26
    float unk28;                    // 0x28
    float unk2C;                    // 0x2C
};

struct SoundEmitterRecord : InstanceRecord {
    char names[EMITTER_SOUND_COUNT][EMITTER_NAME_SIZE]; // 0x50
    SoundEmitterParams params;      // 0xB0
};

struct SoundEmitterHeader : InstanceHeader {
    Sound *sounds[EMITTER_SOUND_COUNT]; // 0x10
    SoundEmitterParams params;      // 0x20
    char name[EMITTER_NAME_SIZE];   // 0x50

    SoundEmitterHeader(const SoundEmitterRecord *record, const WadEntry *entry);
    SoundEmitterHeader(int type, float value28, float value2C);
    SoundEmitterHeader();

    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }

    // Start at unit scale with no flags.
    void Init(int soundType, float value28, float value2C) {
        params.type = soundType;
        params.settings.requestedSound = 0;
        params.settings.scale = SOUND_SCALE_ONE;
        params.settings.unk8 = 0;
        params.settings.unkC = 0;
        params.settings.unk10[0] = 0;
        params.settings.unk10[1] = 0;
        params.settings.unk10[2] = 0;
        params.settings.unk10[3] = 0;
        params.settings.unk20 = 0;
        params.unk25 = 0;
        params.flags = 0;
        params.unk28 = value28;
        params.unk2C = value2C;
    }

    // Headers built without a file have no sounds yet.
    void ClearSounds() {
        for (int i = 0; i < EMITTER_SOUND_COUNT; i++) {
            sounds[i] = 0;
        }
    }
};

// The list has an out-of-line implicit constructor that resets both links.
struct SoundEmitterList : ServerNodeHead {
    // Only the order in Play shows the assert. The address of the new
    // link is formed before the address of the list head.
    void PushBack(SoundLink *link) {
        GAME_ASSERT();
        link->InsertBefore(this);
    }

    PlayingSound *PopFront() {
        SoundLink *link = static_cast<SoundLink *>(next);
        link->Unlink();
        return static_cast<PlayingSound *>(link);
    }
};

// A point that hears the emitters, linked into the list at 0x002FD8C0. It follows
// an instance, or stays at its local matrix if it has none.
struct SoundListener : RenderLink {
    int unk8;                       // 0x8  SOUND_SCALE_ONE at first
    PlacedInstance *owner;          // 0xC  null for none
    Matrix local;                   // 0x10
    Matrix world;                   // 0x50
    Matrix inverse;                 // 0x90  of the world matrix

    SoundListener(PlacedInstance *instance);
    void Update();

    // The loop exit in Slot3 of the emitters' group is padded. Without the assert before the copy,
    // the compiler removes the read of the position as well.
    void GetPosition(Vector &position) const {
        GAME_ASSERT();
        position = world.w;
    }

    void *operator new(unsigned int size) {
        return AllocateAligned(size, sizeof(Vector));
    }
};

// Walks the list of all listeners.
struct SoundListenerIterator : ServerNodeIterator {
    SoundListenerIterator(RenderLink *list) : ServerNodeIterator(list) {}

    SoundListener *Get() const {
        return static_cast<SoundListener *>(current);
    }
};

struct SoundEmitter : ServerInstance {
    Class_002BE1F0 *server;         // 0x70
    SoundEmitterList list;          // 0x74
    SoundListener *listener;        // 0x7C
    float unk80;                    // 0x80  minimum level, or a gate with flag 8
    int unk84;                      // 0x84  added to the volume in the next update
    int unk88;                      // 0x88  volume factor, SOUND_SCALE_ONE is one
    Sound *sounds[EMITTER_SOUND_COUNT]; // 0x8C
    SoundEmitterParams params;      // 0x9C
    short currentSound;             // 0xCC  one-based, zero for none
    unsigned char playingCount;     // 0xCE
    signed char pauseDepth;         // 0xCF
    unsigned int key;               // 0xD0

    SoundEmitter(SoundEmitterHeader *header, Class_002BE1F0 *server);
    ~SoundEmitter();
    void Bind();
    void ActivateSounds();
    void DeactivateSounds();
    void Reset();
    int HasSound(const Sound *sound);
    void EndLoops();
    void Play(const Sound *sound);
    void PlayByName(const char *name);
    void StopSounds();
    void StopSound(const Sound *sound);
    void StopByName(const char *name);
    void StopNow();
    void SelectSound(int index);
    void Pause();
    void Resume();
    bool IsPaused() const;
    bool func_00170EA8();
    void func_00171008();
    void func_00171060(const SoundListener *source, float level, int volume);
    void func_00171090(const SoundListener *source, int volume, int mode);
    void SetListener(SoundListener *value);
    void RemoveSounds();
    void SetScale(int value);
    void func_001711C0(int value);
    void func_001711C8(int index, int value);
    void SetType(int type);
    void func_00171240(unsigned int value, int index);

    // The index is one-based.
    Sound *SoundAt(int index) const {
        return index ? sounds[index - 1] : 0;
    }

    void *operator new(unsigned int, Pool *pool) {
        return func_0013DA10(pool);
    }

    // The server returns the instance to its pool.
    void operator delete(void *) {}
};

const int SOUND_REGION_NAME_SIZE = 24;

// The record of one part of a collision shape in the sound list. With a mode the
// part has a direction, and the hit's depth is a fraction of the way through it
// (func_0013A570). Without one it is the distance to the nearest face. The names
// are of emitters in the shape's wad.
struct SoundRegion {
    char name[SOUND_REGION_NAME_SIZE]; // 0x0
    float fadeDepth;                // 0x18  where the full volume begins, in units of 16
    int volume;                     // 0x1C  without a mode, up to SOUND_SCALE_ONE
    signed char mode;               // 0x20  for SoundEmitter::func_00171090
    signed char direction[3];       // 0x21
    char name2[SOUND_REGION_NAME_SIZE]; // 0x24
    unsigned char startVolume[2];   // 0x3C  one for each emitter, at depth 0
    unsigned char endVolume[2];     // 0x3E  at depth 1
};

// func_00229E90 interpolates all 16 levels and copies the set to current.
// The last is "Base Reverb" in the group name table.
struct SoundVolumeSet {
    float level[SOUND_GROUP_COUNT]; // 0x0
};

struct SoundVolumes {
    SoundVolumeSet current;         // 0x0
    SoundVolumeSet sent;            // 0x40  levels at the last send, before scaling and fading
};

struct SoundReverb {
    int value;                      // 0x0  picked by Slot3 of the emitters' group
    int sent;                       // 0x4  the value last sent to the driver
};

extern ServerNodeHead D_002FD8C0;   // the listeners
extern int D_0029C314;              // listeners made
extern SoundListener *D_003053EC;   // the first listener, made without an owner
extern float D_0029C370;            // weighted sum of func_00172870
extern float D_0029C374;            // sum of the weights
extern int D_0032EC50;              // 1 while server 0 has the servers paused, which blocks sound selection
extern float soundDirectionality;   // of type 1 emitters
extern int D_0029C320;              // slow-motion offset, except for groups 1 and 11
extern const char *reverbPresetNames[REVERB_PRESET_COUNT];
extern int reverbPresets[REVERB_PRESET_COUNT]; // index 0 uses unk20
extern int overrideReverb;
extern float soundDoppler;
extern float soundDopplerLimit;
extern float soundSlowMoScale;
extern float soundSlowMoMaxSlew;
extern float D_0029C384;            // the slow-motion offset before truncation
extern float D_0029C644;            // the offset follows the log of these two multiplied
extern float D_0029C648;
extern SoundVolumes D_00334E98;
extern SoundReverb D_00334F18;

extern "C" int func_00171318(int start, int end, float amount);
extern "C" int func_00171370(void);
extern "C" void func_00172870(int value, float weight);

struct Setting;
struct SettingGroup;
extern "C" void func_00172778(const char *path);
// Both return the entry they make for the value.
extern "C" Setting *func_0017DB30(const char *path, const char *name, float *value);
extern "C" Setting *func_0017DDB0(const char *path, const char *name, int *value);
extern "C" void func_0017E0A8(const char *path, const char *name, int *value);
// Does nothing.
extern "C" void func_0017E528(const char *path);
// Find or create the group at this path and restore the previous group.
extern "C" SettingGroup *func_0017E6E0(const char *path);

// Whether the id may be used. An empty id passes. An id with all bits set, or one whose
// slot holds another bank now, fails. The callers then drop the sound, do not start it,
// or look it up again.
extern "C" int func_00173430(const SoundId *id);
extern "C" bool func_00173510(const Sound *sound);
// Whether the sound repeats. A reference is resolved first.
extern "C" bool func_00173528(Sound *sound);
// Return 1 for a valid cache entry or a successful lookup in the wads.
extern "C" int func_00173570(SoundReference *reference);
// The driver's reply to a start or a change of a playing sound.
extern "C" void func_001738D8(int handle, long user);
// The angle of a direction, in radians.
extern "C" float func_00183BF0(float x, float z);

#endif
