#include "game/soundEmitter.h"
#include "game/stdDynaStringDB.h"
#include "game/wadContext.h"

// The header constructor in assembly references both strings. Several
// tables and another constructor also use "None".
const char D_002B13D8[] = "None";
const char D_002B25E0[] = "RSE_";

// Each set bit selects one group. The mask shifts as a signed value.
void func_00170300(int mask, int scale, int offset) {
    for (int i = 0; mask && i < SOUND_GROUP_COUNT; i++) {
        if (mask & 1) {
            D_003053F0[i].scale = scale;
            D_003053F0[i].offset = offset;
        }
        mask >>= 1;
    }
}

#ifdef NONMATCHING
// Copy the wad entry's name with the sound prefix over its first four
// characters. A pointer to the prefix gives the unaligned four-byte copy.
static inline void SetPrefix(char *name, const char *prefix) {
    memcpy(name, prefix, sizeof(D_002B25E0) - 1);
}

static inline void SetEmitterName(char *name, const WadEntry *entry) {
    if (entry) {
        func_00289910(name, entry->name);
        SetPrefix(name, D_002B25E0);
    } else {
        *name = 0;
    }
}

// The original computes the address of a record's name once for each use, so
// each use is an inline function of its own.
static inline bool IsEmpty(const char *name) {
    return !name[0];
}

static inline bool IsNone(const char *name) {
    return !func_0028D270(name, D_002B13D8);
}

static inline Sound *FindSound(const char *name) {
    return func_001752E8(name);
}

// Name the header after its wad entry and look up each sound of the record.
// A few instructions still differ from the original.
SoundEmitterHeader::SoundEmitterHeader(const SoundEmitterRecord *record, const WadEntry *entry)
    : InstanceHeader(record, 0) {
    SetEmitterName(name, entry);
    for (int i = 0; i < EMITTER_SOUND_COUNT; i++) {
        if (IsEmpty(record->names[i]) || IsNone(record->names[i])) {
            sounds[i] = 0;
        } else {
            sounds[i] = FindSound(record->names[i]);
            // The padded join after the lookup shows the assert.
            GAME_ASSERT();
        }
    }

    params.settings = record->params.settings;
    // Only the order shows the assert. The return value is set after the
    // store of the settings' last word.
    GAME_ASSERT();
    params.unk20 = record->params.unk20;
    params.type = record->params.type;
    params.unk25 = record->params.unk25;
    params.flags = record->params.flags;
    params.unk28 = record->params.unk28;
    params.unk2C = record->params.unk2C;
}
#endif

// Make an unnamed header with caller-supplied parameters.
SoundEmitterHeader::SoundEmitterHeader(int type, float value28, float value2C)
    : InstanceHeader(SOUND_EMITTER_TYPE, 0) {
    ClearSounds();
    Init(type, value28, value2C);
    name[0] = 0;
}

// The default header also clears both floats.
SoundEmitterHeader::SoundEmitterHeader() : InstanceHeader(SOUND_EMITTER_TYPE, 0) {
    ClearSounds();
    Init(0, 0.0f, 0.0f);
    name[0] = 0;
}

// Register the instance only if the name is free. The padded target of
// the empty-name test shows the assert.
SoundEmitter::SoundEmitter(SoundEmitterHeader *header, Class_002BE1F0 *server)
    : ServerInstance(header), server(server) {
    params.settings = header->params.settings;
    params.unk20 = header->params.unk20;
    params.type = header->params.type;
    params.unk25 = header->params.unk25;
    params.flags = header->params.flags;
    params.unk28 = header->params.unk28;
    params.unk2C = header->params.unk2C;
    unkCC = 0;
    unkCE = 0;
    unkCF = 0;

    // Only the order shows the assert. The loop index is cleared after
    // the parameter stores.
    GAME_ASSERT();
    for (int i = 0; i < EMITTER_SOUND_COUNT; i++) {
        sounds[i] = header->sounds[i];
    }

    key = 0;
    const char *name = header->name;
    if (name[0]) {
        if ((header->params.flags & EMITTER_REGISTER_BY_NAME) && !func_0017A658(name)) {
            key = func_00175B38(func_00175958(), name, this);
        }
        GAME_ASSERT();
    }
}

// Remove the registered name before emptying the list.
SoundEmitter::~SoundEmitter() {
    if (key) {
        func_00175C78(func_00175958(), key);
    }
    func_00171100(this);
}

// Give the attachment the emitter parameters once its node is available.
void SoundEmitter::Bind() {
    if (!(params.flags & EMITTER_BOUND)) {
        AttachmentNode *node = func_00130240();
        if (node) {
            *node->unk60 = &params;
            *node->unk64 = EMITTER_BIND_COUNT;
            params.flags |= EMITTER_BOUND;
        }
    }
}
