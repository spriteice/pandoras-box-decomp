#ifndef GAME_SOUNDEMITTER_H
#define GAME_SOUNDEMITTER_H

#include "game/serverContext.h"

const unsigned int SOUND_EMITTER_TYPE = 0x1A;
const int EMITTER_SOUND_COUNT = 4;
const int EMITTER_NAME_SIZE = 24;
const int EMITTER_BIND_COUNT = 9;
const int SOUND_GROUP_COUNT = 16;
const int SOUND_SCALE_ONE = 0x400;
const unsigned int EMITTER_REGISTER_BY_NAME = 2;
const unsigned int EMITTER_BOUND = 0x800;

struct SoundGroupSettings {
    int scale;                      // 0x0
    int offset;                     // 0x4
};

extern SoundGroupSettings D_003053F0[SOUND_GROUP_COUNT];
extern "C" void func_00170300(int mask, int scale, int offset);

extern "C" const char D_002B13D8[];
extern "C" const char D_002B25E0[];

struct Sound;
struct Class_002BE1F0;
extern "C" Sound *func_001752E8(const char *name);

// Both copies move these eight words together, with only word alignment.
struct SoundSettings {
    int unk0;                       // 0x0
    int scale;                      // 0x4
    int unk8;                       // 0x8
    int unkC;                       // 0xC
    int unk10;                      // 0x10
    int unk14;                      // 0x14
    int unk18;                      // 0x18
    int unk1C;                      // 0x1C
};

// A whole-block assignment copies the last 16 bytes as a group. A shared
// Copy method forms two extra pointers in the instance constructor.
struct SoundEmitterParams {
    SoundSettings settings;         // 0x0
    int unk20;                      // 0x20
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

    // Start at unit scale with no flags.
    void Init(int soundType, float value28, float value2C) {
        params.type = soundType;
        params.settings.unk0 = 0;
        params.settings.scale = SOUND_SCALE_ONE;
        params.settings.unk8 = 0;
        params.settings.unkC = 0;
        params.settings.unk10 = 0;
        params.settings.unk14 = 0;
        params.settings.unk18 = 0;
        params.settings.unk1C = 0;
        params.unk20 = 0;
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
struct SoundEmitterList : ServerNodeHead {};

struct SoundEmitter : ServerInstance {
    Class_002BE1F0 *server;         // 0x70
    SoundEmitterList list;          // 0x74
    char pad7C[0x10];               // 0x7C
    Sound *sounds[EMITTER_SOUND_COUNT]; // 0x8C
    SoundEmitterParams params;      // 0x9C
    unsigned short unkCC;           // 0xCC
    unsigned char unkCE;            // 0xCE
    unsigned char unkCF;            // 0xCF
    unsigned int key;               // 0xD0

    SoundEmitter(SoundEmitterHeader *header, Class_002BE1F0 *server);
    ~SoundEmitter();
    void Bind();

    // The server returns the instance to its pool.
    void operator delete(void *) {}
};

extern "C" void func_00171100(SoundEmitter *emitter);

#endif
