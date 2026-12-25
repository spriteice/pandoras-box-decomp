#include "game/soundEmitter.h"
#include "game/Class_002BE1F0.h"
#include "game/serverItem4.h"
#include "game/snd.h"
#include "game/stdDynaStringDB.h"
#include "game/wadContext.h"

// Several tables and another constructor also use "None".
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

// The original scales the index again for each use of a record's name, so each
// use is an inline function of its own.
static inline bool IsEmpty(const char *name) {
    return !name[0];
}

static inline bool IsNone(const char *name) {
    return !func_0028D270(name, D_002B13D8);
}

static inline Sound *FindSound(const char *name) {
    return func_001752E8(name);
}

// Name the header after its wad entry, with the sound prefix over the first
// four characters, and look up each sound of the record.
SoundEmitterHeader::SoundEmitterHeader(const SoundEmitterRecord *record, const WadEntry *entry)
    : InstanceHeader(record, 0) {
    if (entry) {
        func_00289910(name, entry->name);
        // A pointer to the prefix gives the unaligned four-byte copy.
        const char *prefix = D_002B25E0;
        memcpy(name, prefix, sizeof(D_002B25E0) - 1);
    } else {
        name[0] = 0;
    }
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
    params.type = record->params.type;
    params.unk25 = record->params.unk25;
    params.flags = record->params.flags;
    params.unk28 = record->params.unk28;
    params.unk2C = record->params.unk2C;
}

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
    params.type = header->params.type;
    params.unk25 = header->params.unk25;
    params.flags = header->params.flags;
    params.unk28 = header->params.unk28;
    params.unk2C = header->params.unk2C;
    currentSound = 0;
    playingCount = 0;
    pauseDepth = 0;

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
    RemoveSounds();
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

// Ask each inactive sound's server to activate it.
void SoundEmitter::ActivateSounds() {
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        PlayingSound *playing = it.Get();
        if (!(playing->flags & SERVER_ITEM_ACTIVE)) {
            ServerOf(playing->type)->Slot6(playing->AsItem());
        }
    }
}

// Only active sounds need to leave the server's active list.
void SoundEmitter::DeactivateSounds() {
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        PlayingSound *playing = it.Get();
        if (playing->flags & SERVER_ITEM_ACTIVE) {
            ServerOf(playing->type)->Slot8(playing->AsItem());
        }
    }
}

// Empty the list and clear the current selection and pause depth.
void SoundEmitter::Reset() {
    RemoveSounds();
    currentSound = 0;
    pauseDepth = 0;
}

// Look for the first matching id. Its address in the header is taken before the loop.
int SoundEmitter::HasSound(const Sound *sound) {
    const SoundId &id = sound->id;
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        if (id.Equals(it.Get()->id)) {
            return 1;
        }
    }
    return 0;
}

// Stop looping sounds and cancel every restart, including the ones
// already cancelled by Stop.
void SoundEmitter::EndLoops() {
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        PlayingSound *playing = it.Get();
        if (playing->id.Loops()) {
            playing->Stop();
        }
        playing->soundFlags &= ~SOUND_RESTART;
    }
}

// Activate and link a new sound before starting it. A null selection ends loops.
void SoundEmitter::Play(const Sound *sound) {
    if (sound) {
        Class_002C0978 *soundServer = server->soundServer;
        PlayingSound *playing =
            PlayingSound::FromItem(soundServer->Slot5(const_cast<Sound *>(sound)));
        if (playing) {
            soundServer->Slot6(playing->AsItem());
            list.PushBack(playing);
            func_00173798(playing, sound);
            if (params.flags & EMITTER_PLAY_WHEN_SILENT) {
                playing->soundFlags |= SOUND_PLAY_WHEN_SILENT;
            }
            if (params.flags & EMITTER_RESTART) {
                playing->soundFlags |= SOUND_RESTART;
            }
            // This becomes bit 0 of the driver's start flags.
            if (params.flags & 0x40) {
                playing->soundFlags |= 0x800;
            }
            playingCount++;
        }
    } else {
        EndLoops();
    }
}

// A missing name leaves any current loops alone.
void SoundEmitter::PlayByName(const char *name) {
    Sound *sound = static_cast<Sound *>(func_0017A658(name));
    if (sound) {
        Play(sound);
    }
}

// Request a stop for every sound on the emitter.
void SoundEmitter::StopSounds() {
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        it.Get()->Stop();
    }
}

// Stop all instances of the requested id, taking its address before the loop.
void SoundEmitter::StopSound(const Sound *sound) {
    const SoundId &id = sound->id;
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        PlayingSound *playing = it.Get();
        if (id.Equals(playing->id)) {
            playing->Stop();
        }
    }
}

// Resolve the registered name before stopping its instances.
void SoundEmitter::StopByName(const char *name) {
    Sound *sound = static_cast<Sound *>(func_0017A658(name));
    if (sound) {
        StopSound(sound);
    }
}

// Stop immediately unless the handle is still pending. Recheck both fields
// after polling since the callback can change them. A bool helper adds six
// instructions.
void SoundEmitter::StopNow() {
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        PlayingSound *playing = it.Get();
        if (playing->waiting || playing->params.handle == SOUND_HANDLE_PENDING) {
            func_0026B918();
        }
        if (playing->waiting || playing->params.handle == SOUND_HANDLE_PENDING) {
            snd_DoExternCall(SMPD, 0x1A, 0x22B, 0, 0, 0, 0);
        }
        if (playing->params.handle != SOUND_HANDLE_PENDING) {
            func_001737F8(playing);
        }
    }
}

// Requesting the same nonzero entry again makes it start over.
void SoundEmitter::SelectSound(int index) {
    if (params.settings.requestedSound == index && index) {
        currentSound = 0;
    }
    params.settings.requestedSound = index;
}

// Pauses nest, and only the first one reaches the sounds. Only the order shows
// the assert. The depth is stored before it is tested.
void SoundEmitter::Pause() {
    pauseDepth++;
    GAME_ASSERT();
    if (pauseDepth == 1) {
        for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
            func_00173848(it.Get());
        }
    }
}

// Only the last resume reaches the sounds, with the same assert as Pause.
void SoundEmitter::Resume() {
    pauseDepth--;
    GAME_ASSERT();
    if (pauseDepth == 0) {
        for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
            func_00173890(it.Get());
        }
    }
}

bool SoundEmitter::IsPaused() const {
    return pauseDepth > 0;
}

static inline float Abs(float value) {
    return __builtin_fabsf(value);
}

static inline float AtLeast(float value, float low) {
    return low >? value;
}

#ifdef NONMATCHING
// Whether the emitter stays quiet because of the rate of the type 3 item on its
// owner. The update then selects no sound. Flag 0x10 stops it at rate zero and
// otherwise derives a setting from the item. Flags 0x4000 and 0x8000 stop it
// while the rate is negative or positive. The original converts the setting to
// an integer within one FPU register and stores it from a general register, in
// the delay slot of the branch. The compiler converts to a second FPU register
// and stores it from there, before the branch.
bool SoundEmitter::func_00170EA8() {
    ServerItem3 *item = owner ? static_cast<ServerItem3 *>(owner->First(3)) : 0;
    if (!item) {
        return false;
    }
    float rate = item->unk3C * D_0029C658;
    if (params.flags & 0x10) {
        if (rate == 0.0f) {
            return true;
        }
        params.settings.unkC = (int)(AtLeast(Abs(func_001019E0(item) / 10.0f), 1.0f) * 32767.0f);
    } else {
        // The original tests the link for null, not for the end of the list.
        AttachmentNodeBase *node = static_cast<AttachmentNodeBase *>(item->head.next);
        if (node) {
            Class_002BFA28 *object = func_00107440(node);
            if (object) {
                rate = object->unkC * (object->node->item->unk3C * D_0029C658);
            }
        }
    }
    if ((params.flags & 0x4000) && rate < 0.0f) {
        return true;
    }
    if ((params.flags & 0x8000) && rate > 0.0f) {
        return true;
    }
    return false;
}
#endif

// Give the current sounds the flag that Play gives new ones.
void SoundEmitter::func_00171008() {
    params.flags |= 0x40;
    for (PlayingSoundIterator it(&list); !it.Done(); it.Advance()) {
        it.Get()->soundFlags |= 0x800;
    }
}

// Raise the level and the added volume for the next update.
void SoundEmitter::func_00171060(const SoundListener *source, float level, int volume) {
    if (listener == source) {
        unk80 = level >? unk80;
        unk84 = volume >? unk84;
    }
}

// Mode 1 raises the added volume and mode 2 scales the volume.
void SoundEmitter::func_00171090(const SoundListener *source, int volume, int mode) {
    if (listener == source) {
        unk80 = 1.0f;
        switch (mode) {
        case 1:
            unk84 = volume >? unk84;
            break;
        case 2:
            unk88 = volume * unk88 >> 10;
            break;
        }
    }
}

void SoundEmitter::SetListener(SoundListener *value) {
    listener = value;
    unk88 = SOUND_SCALE_ONE;
    unk84 = 0;
}

// Unlink every sound. An active one is left for its server to remove, the
// others go at once. Only the order shows the assert. The links are cleared
// before the flags are read.
void SoundEmitter::RemoveSounds() {
    while (!list.Empty()) {
        PlayingSound *playing = list.PopFront();
        GAME_ASSERT();
        playing->flags |= 3;
        if (!(playing->flags & SERVER_ITEM_ACTIVE)) {
            ServerOf(playing->type)->Slot9(playing->AsItem());
        }
    }
}

void SoundEmitter::SetScale(int value) {
    params.settings.scale = value;
}

void SoundEmitter::func_001711C0(int value) {
    params.settings.unkC = value;
}

void SoundEmitter::func_001711C8(int index, int value) {
    params.settings.unk10[index] = value;
}
