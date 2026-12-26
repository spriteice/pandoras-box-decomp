#include "game/soundEmitter.h"
#include "game/Class_002BE1F0.h"
#include "game/ballHull.h"
#include "game/serverItem4.h"
#include "game/libc.h"
#include "game/snd.h"
#include "game/stdDynaStringDB.h"
#include "game/timeStep.h"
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

// Truncate within one FPU register, then move the result to a general register.
// spriteice allowed this exception for func_00170EA8 only. Use a cast elsewhere.
static inline int ToInt(float value) {
    float word;
    int result;
    asm("cvt.w.s %0, %1" : "=f"(word) : "f"(value));
    asm("mfc1 %0, %1" : "=r"(result) : "f"(word));
    return result;
}

static inline float Abs(float value) {
    return __builtin_fabsf(value);
}

static inline float AtLeast(float value, float low) {
    return low >? value;
}

// Whether the emitter stays quiet because of the rate of the type 3 item on its
// owner. The update then selects no sound. Flag 0x10 stops it at rate zero and
// otherwise derives a setting from the item. Flags 0x4000 and 0x8000 stop it
// while the rate is negative or positive.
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
        params.settings.unkC = ToInt(AtLeast(Abs(func_001019E0(item) / 10.0f), 1.0f) * 32767.0f);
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

// An emitter of type 0 has no listener. A change to or from it removes the sounds,
// and func_00172B20 clears the listener or finds one.
void SoundEmitter::SetType(int type) {
    if (type != params.type) {
        if (params.type == 0 || type == 0) {
            RemoveSounds();
            params.type = type;
            func_00172B20(this);
        } else {
            params.type = type;
        }
    }
}

// Replace the low or high half of the scale. The value is not masked.
void SoundEmitter::func_00171240(unsigned int value, int index) {
    int shift = index * 16;
    params.settings.scale = (params.settings.scale & (0xFFFF0000 >> shift)) | (value << shift);
}

// Only the order shows the assert. The other fields are stored before the
// address of the first matrix is formed.
SoundListener::SoundListener(PlacedInstance *instance) {
    next = 0;
    prev = 0;
    unk8 = SOUND_SCALE_ONE;
    owner = instance;
    GAME_ASSERT();
    SetIdentity(local);
    SetIdentity(world);
    SetIdentity(inverse);
}

// Blend two volumes and scale the result from 255 to SOUND_SCALE_ONE. Equal
// volumes come back unscaled, a bug of the original.
int func_00171318(int start, int end, float amount) {
    if (start == end) {
        return start;
    }
    float low = start * (1024.0f / 255.0f);
    float high = end * (1024.0f / 255.0f);
    return (int)(amount * (high - low) + low);
}

// Called for each sound region around a listener. The shape's wad is current
// while the emitters are looked up. The padded else label shows the first assert,
// and the restores in the delay slots of the branches to the end show the second.
int func_00171370() {
    if (D_002C7790.server) {
        SoundRegion *region = static_cast<SoundRegion *>(D_002C7790.unk2C);
        SoundListener *listener = static_cast<SoundListener *>(D_0032F170.unk20);
        if (region->mode) {
            ServerOf(D_002C7790.server->type)->Slot16(D_002C7790.server);
            SoundEmitter *first = static_cast<SoundEmitter *>(func_0017A658(region->name));
            SoundEmitter *second = static_cast<SoundEmitter *>(func_0017A658(region->name2));
            ServerOf(27)->Slot17();
            float amount = D_002C7790.depth;
            if (first) {
                first->func_00171090(
                    listener, func_00171318(region->startVolume[0], region->endVolume[0], amount),
                    region->mode);
            }
            if (second) {
                second->func_00171090(
                    listener, func_00171318(region->startVolume[1], region->endVolume[1], amount),
                    region->mode);
            }
            GAME_ASSERT();
        } else {
            ServerOf(D_002C7790.server->type)->Slot16(D_002C7790.server);
            SoundEmitter *emitter = static_cast<SoundEmitter *>(func_0017A658(region->name));
            ServerOf(27)->Slot17();
            if (emitter) {
                float depth = D_002C7790.depth;
                float fadeDepth = region->fadeDepth * 16.0f;
                int volume = region->volume;
                float level = depth >= fadeDepth ? 1.0f : depth / fadeDepth;
                emitter->func_00171060(listener, level, (int)(volume * level));
            }
            GAME_ASSERT();
        }
    }
    return COLLISION_CONTINUE;
}

// Follow the owner and pass the regions around the listener to func_00171370.
// The query looks in the sound tree only for this call.
void SoundListener::Update() {
    if (owner) {
        world = Multiply(owner->World(), local);
    } else {
        world = local;
    }
    inverse = func_00185318(world);

    D_0029BCF8->tree = D_0029BCF8->trees[COLLISION_SOUND_TREE];
    D_0032F170.unk0 = 0;
    D_0032F170.unk4 = 0;
    D_0032F170.unk8 = func_00171370;
    D_0032F170.unkC = COLLISION_QUERY_DEPTH;
    D_0032F170.unk10 = 0;
    D_0032F170.unk14 = 0;
    D_0032F170.unk18 = 0;
    D_0032F170.unk1C = 0;
    D_0032F170.unk20 = this;
    D_0032F170.unk24 = 0;
    // The original passes the local position, not the world one.
    func_0011E5E8(D_0029BCF8, local.w);
    D_0029BCF8->tree = D_0029BCF8->trees[0];
}

// ServerManager's slots have the type of its own items, the servers.
static inline SoundEmitter *EmitterOf(Class_002C0978 *item) {
    return static_cast<SoundEmitter *>(static_cast<ServerItem *>(item));
}

// The first server sets up the pool in the current wad. Later ones find it on
// the wad's pool list.
Class_002BE1F0::Class_002BE1F0(const ServerRecord *record) : Class_002BFC10(record) {
    wadContext *current = CurrentWad();
    ServerNodeHead *list = current->PoolList(SOUND_EMITTER_TYPE);
    if (!list) {
        pool = func_00187868(current, SOUND_EMITTER_TYPE, sizeof(SoundEmitter), 0, 16,
                             sizeof(Vector));
    } else {
        pool = static_cast<WadPoolNode *>(list->next)->pool;
    }
    soundServer = static_cast<Class_002C2F80 *>(ServerOf(SOUND_TYPE))->objects.Top();
}

Class_002BE1F0::~Class_002BE1F0() {}

// Make the emitter in the wad's pool.
ServerItem *Class_002BE1F0::Slot19(ItemHeader *header) {
    return new (pool) SoundEmitter(static_cast<SoundEmitterHeader *>(header), this);
}

// Record the server index. As in ItemServer::Slot22, the original loads the whole
// word and stores its low half.
int Class_002BE1F0::Slot22(Class_002C0978 *item, ItemHeader *header) {
    func_00172B20(EmitterOf(item));
    unsigned int index = unk1C;
    item->unk6 = index;
    return 1;
}

// Destroy the emitter in place before returning its storage.
void Class_002BE1F0::Slot21(Class_002C0978 *item) {
    EmitterOf(item)->~SoundEmitter();
    func_0013DB18(pool, item);
}

int Class_002BE1F0::Slot25(Class_002C0978 *item) {
    EmitterOf(item)->ActivateSounds();
    return 1;
}

int Class_002BE1F0::Slot24(Class_002C0978 *item) {
    EmitterOf(item)->DeactivateSounds();
    return 1;
}

// Make the header on the current heap. The record starts with the same tag as an
// ItemHeader.
ItemHeader *Class_002BE1F0::Slot10(const WadEntry *entry, const ItemHeader *data) {
    return new SoundEmitterHeader(reinterpret_cast<const SoundEmitterRecord *>(data), entry);
}

// Clamp the driver values. The last clamp pads the start of the byte loop.
// In both volume clamps the upper bound is loaded first.
static inline int Clamp(int value, int low, int high) {
    GAME_ASSERT();
    value = value >? low;
    return value <? high;
}

// Each volume has its own channel bit in addition to the volume bit.
static inline void SetVolume(PlayingSound *playing, int i, int volume) {
    volume = Clamp(volume, 0, SOUND_SCALE_ONE);
    if (playing->params.volume[i] != volume) {
        playing->params.volume[i] = volume;
        playing->params.dirty |= i ? 0x401 : 0x801;
    }
}

// Wrap to a full turn. Negative multiples of a turn stay at zero.
static inline int WrapAngle(int angle, int full) {
    int result = angle % full;
    if (!result || angle > 0) {
        angle = result;
    } else {
        angle = result + full;
    }
    return angle;
}

// The padded join after wrapping the first angle shows the assert.
static inline void SetAngle(PlayingSound *playing, int i, int angle) {
    GAME_ASSERT();
    angle = WrapAngle(angle, 360);
    if (playing->params.angle[i] != angle) {
        playing->params.angle[i] = angle;
        playing->params.dirty |= i ? 0x404 : 0x804;
    }
}

// Cap the sum before applying the emitter's volume factor.
static inline int LimitVolume(int value, int high) {
    return value <? high;
}

// Update every emitter: select its sound, work out the level, volumes and angles
// from the listener, pass what changed to the driver and unlink finished sounds.
void Class_002BE1F0::Slot3() {
    ManagerIterator it(first);
    while (!it.Done()) {
        SoundEmitter *emitter = EmitterOf(it.Get());
        it.Advance();
        if (emitter->flags & SERVER_ITEM_SKIP_UPDATE) {
            continue;
        }
        if (emitter->flags & 3) {
            Slot8(emitter);
            continue;
        }
        if (!emitter->func_001302B8()) {
            continue;
        }

        int requested = emitter->params.settings.requestedSound;
        if ((emitter->params.flags & 0xC010) && emitter->func_00170EA8()) {
            requested = 0;
            // The join before the two lookups is padded.
            GAME_ASSERT();
        }
        Sound *playingNow = emitter->SoundAt(emitter->currentSound);
        Sound *wanted = emitter->SoundAt(requested);
        if (emitter->params.flags & EMITTER_BOUND) {
            emitter->params.settings.requestedSound =
                static_cast<SoundEmitterHeader *>(emitter->header)->params.settings.requestedSound;
        }
        if (!D_0032EC50 && playingNow != wanted) {
            emitter->currentSound = requested;
            emitter->Play(wanted);
        }

        int added = emitter->unk84;
        float least = emitter->unk80;
        int factor = emitter->unk88;
        emitter->playingCount = 0;
        emitter->unk84 = 0;
        emitter->unk80 = 0.0f;
        emitter->unk88 = SOUND_SCALE_ONE;

        if (emitter->list.Empty()) {
            continue;
        }

        int volume = emitter->params.settings.scale & 0xFFFF;
        int angle = emitter->params.settings.unk8 & 0xFFFF;
        int secondVolume = 0;
        int secondAngle = 0;
        float level = emitter->unk80;
        switch (emitter->params.type) {
        case 0:
        default:
            secondVolume = (unsigned int)emitter->params.settings.scale >> 16;
            secondAngle = (unsigned int)emitter->params.settings.unk8 >> 16;
            break;
        case 1:
        case 2:
        case 3: {
            Matrix world;
            emitter->func_00130140(&world);
            Quadword position = world.w.q;
            // Only the order shows the assert. The position is loaded before the listener.
            GAME_ASSERT();
            SoundListener *listener = emitter->listener;
            Quadword delta = Subtract(position, listener->world.w.q);
            float distance = SquareRoot(Dot(delta, delta));
            float inner = emitter->params.unk28 * 16.0f;
            float outer = inner + emitter->params.unk2C * 16.0f;
            if (distance < inner) {
                level = 1.0f;
            } else if (distance < outer) {
                level = (outer - distance) / (outer - inner);
            }
            volume = (int)(level * volume * listener->unk8) >> 10;
            if (emitter->params.flags & 8) {
                if (least <= 0.0f) {
                    level = 0.0f;
                    volume = 0;
                }
            } else {
                level = level >? least;
            }
            volume = LimitVolume(volume + added, SOUND_SCALE_ONE);
            volume = volume * factor >> 10;
            if (volume > 0) {
                if (emitter->params.type == 1 || emitter->params.type == 3) {
                    const Matrix &inverse = listener->inverse;
                    Vector local;
                    local.q = Transform(inverse, position);
                    float x = GetX(local.q);
                    float z = GetX(NegativeZ(local.q));
                    float degrees = func_00183BF0(x, z) / 3.141592f * 180.0f;
                    if (emitter->params.type == 3) {
                        angle = (int)((1.0f - level) * degrees);
                    } else {
                        angle = (int)degrees;
                        float k = soundDirectionality;
                        Vector direction = NormalizeDirection(local);
                        Quadword gain = SubtractZ(PackX(1.0f), direction.q);
                        // Only the order shows these two asserts. The multiply by k
                        // precedes the load of 0.5, and both precede 1 - k.
                        GAME_ASSERT();
                        gain = ScaleX(gain, PackX(k));
                        gain = ScaleX(gain, PackX(0.5f));
                        GAME_ASSERT();
                        gain = AddToX(gain, PackX(1.0f - k));
                        // The join after the angle paths is padded. The gain
                        // is complete before the volume is converted to float.
                        GAME_ASSERT();
                        float unscaled = volume;
                        volume = (int)(unscaled * GetX(gain));
                    }
                }
                secondAngle = angle;
            }
            break;
        }
        }

        if (level > 0.0f && (emitter->params.flags & 1)) {
            int value = emitter->params.settings.unk20;
            if (emitter->params.unk25) {
                value = reverbPresets[emitter->params.unk25];
            }
            func_00172870(value, level);
            // The join at the first load of the sound list is padded.
            GAME_ASSERT();
        }

        PlayingSoundIterator walk(&emitter->list);
        while (!walk.Done()) {
            PlayingSound *playing = walk.Get();
            walk.Advance();
            bool live = (playing->params.handle || playing->state == SOUND_START ||
                         (playing->soundFlags & SOUND_RESTART)) && func_00173430(&playing->id);
            if (live) {
                unsigned int group = playing->id.value >> 28;
                unsigned int scale = D_003053F0[group].scale;
                int firstScaled = volume * scale >> 10;
                int secondScaled = secondVolume * scale >> 10;
                int offset = D_003053F0[group].offset;
                if (group != 1 && group != 11) {
                    offset += D_0029C320;
                }
                int setting = emitter->params.settings.unkC;
                SetVolume(playing, 0, firstScaled);
                SetAngle(playing, 0, angle);
                SetVolume(playing, 1, secondScaled);
                SetAngle(playing, 1, secondAngle);
                if (playing->params.unk10 != offset) {
                    playing->params.unk10 = offset;
                    playing->params.dirty |= 8;
                }
                int value = Clamp(setting, -32768, 32767);
                if (playing->params.unk12 != value) {
                    playing->params.unk12 = value;
                    playing->params.dirty |= 0x10;
                }
                // The padded target after the last clamp starts the byte loop.
                for (int i = 0; i < 4; i++) {
                    signed char byte = emitter->params.settings.unk10[i];
                    // The join at the loop increment is padded.
                    GAME_ASSERT();
                    if (playing->params.unk4[i] != byte) {
                        playing->params.unk4[i] = byte;
                        playing->params.dirty |= 1 << (15 - i);
                    }
                }
                emitter->playingCount++;
            } else {
                static_cast<SoundLink *>(playing)->Unlink();
                if (playing->flags & SERVER_ITEM_ACTIVE) {
                    // The assert in ServerOf accounts for the padded join before Slot9.
                    ServerOf(playing->type)->Slot8(playing->AsItem());
                }
                ServerOf(playing->type)->Slot9(playing->AsItem());
            }
        }
    }
}

// Give every emitter that has a type the same listener.
void Class_002BE1F0::func_00172230(SoundListener *listener) {
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        SoundEmitter *emitter = EmitterOf(it.Get());
        if (emitter->params.type != 0) {
            emitter->SetListener(listener);
        }
    }
}

// Start the sounds of every emitter.
void Class_002BE1F0::func_00172298() {
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        EmitterOf(it.Get())->ActivateSounds();
    }
}

// Stop the sounds of every emitter at once.
void Class_002BE1F0::func_001722E0() {
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        SoundEmitter *emitter = EmitterOf(it.Get());
        emitter->StopNow();
        emitter->DeactivateSounds();
    }
}

// Make a server and add it at the end of the list.
Class_002C0978 *Class_002BE110::Slot19(ItemHeader *header) {
    Class_002BE1F0 *server = new Class_002BE1F0(static_cast<ServerRecord *>(header));
    list.PushBack(server);
    return server;
}

// Take the server off the list and let its virtual destructor free it. Only the
// order shows the assert. The server is saved before the list's address is formed.
void Class_002BE110::Slot21(Class_002C0978 *server) {
    GAME_ASSERT();
    list.Remove(server);
    delete server;
}

// Pass the listener on to every server.
void Class_002BE110::func_00172458(SoundListener *listener) {
    for (ServerItemListIterator it(&list.head); !it.Done(); it.Advance()) {
        ServerItem *item = static_cast<ServerItemNode *>(it.current)->item;
        static_cast<Class_002BE1F0 *>(item)->func_00172230(listener);
    }
}

// Start the sounds of the server's emitters.
int Class_002BE110::Slot25(Class_002C0978 *server) {
    static_cast<Class_002BE1F0 *>(server)->func_00172298();
    return 1;
}

// Stop them at once.
int Class_002BE110::Slot24(Class_002C0978 *server) {
    static_cast<Class_002BE1F0 *>(server)->func_001722E0();
    return 1;
}

// Register the group, then look up the new manager by its assigned slot.
inline void Class_002C2F80::Slot2() {
    Class_002C07E0::Slot2();
    unsigned int slot = Add(Slot22());
    defaultIndex = slot;
    Class_002C3040 *manager = static_cast<Class_002C3040 *>(DefaultServer());
    manager->group = this;
    manager->unk6 = slot;
    manager->Slot2();
}

// Assign the next context list to emitters, make the listener that has no owner and
// set every sound group to unit scale without an offset.
Class_002BE050::Class_002BE050(const ServerGroupRecord *record) : Class_002C2F80(record) {
    func_00135FC0(SOUND_EMITTER_TYPE);
    D_003053EC = func_00172A60(0);
    func_00170300(-1, SOUND_SCALE_ONE, 0);
}

Class_002BE050::~Class_002BE050() {}

// Add the sound settings to a list, probably a debug menu. Preset 0 is "Custom", an
// emitter's own value, and has no entry.
void func_00172778(SettingList *list) {
    func_0017E0A8(list, "Override Reverb", &overrideReverb);
    for (int i = 1; i < REVERB_PRESET_COUNT; i++) {
        func_0017DDB0(list, reverbPresetNames[i], &reverbPresets[i]);
    }
    func_0017E528(list);
    func_0017DB30(list, "Doppler", &soundDoppler);
    func_0017DB30(list, "Directionality", &soundDirectionality);
    func_0017DB30(list, "Doppler Limit", &soundDopplerLimit);
    func_0017DB30(list, "Slow Mo Scale", &soundSlowMoScale);
    func_0017DB30(list, "Slow Mo Max Slew", &soundSlowMoMaxSlew);
}

// Add a value, relative to the whole part of D_00334ED4, to a weighted sum.
void func_00172870(int value, float weight) {
    D_0029C370 += (value - (int)D_00334ED4) * weight;
    D_0029C374 += weight;
}

// Only the order shows the assert. The accumulated pitch is read between
// the two limits on the change.
static inline void SlewPitch(float &pitch, float step, float limit) {
    step = step >? -limit;
    GAME_ASSERT();
    float current = pitch;
    pitch = current + (step <? limit);
}

// Limit the slow-motion change, then update listeners and average the reverb offsets.
void Class_002BE050::Slot3() {
    float pitch = logf(D_0029C648 * D_0029C644) / logf(2.0f) * 1524.0f * soundSlowMoScale;
    float dt = D_0029C64C;
    float limit = soundSlowMoMaxSlew * dt;
    SlewPitch(D_0029C384, pitch - D_0029C320, limit);
    D_0029C320 = (int)D_0029C384;
    // Only the order shows the assert. The pitch store precedes both sums' addresses.
    GAME_ASSERT();

    D_0029C370 = 0.0f;
    D_0029C374 = 0.0f;
    for (SoundListenerIterator it(&D_002FD8C0); !it.Done(); it.Advance()) {
        it.Get()->Update();
        Vector position;
        it.Get()->GetPosition(position);
        // The loop head and exit are padded. Only the order shows the second
        // assert. The iterator reads the next link before the list head.
        GAME_ASSERT();
    }
    Class_002C2F80::Slot3();

    int base = (int)D_00334ED4;
    int reverb = base;
    if (D_0029C374 != 0.0f) {
        reverb += (int)(D_0029C370 / D_0029C374);
    }
    D_00334F18 = overrideReverb ? base : reverb;
}

// Make a listener and add it to the list. One without an owner is not given to the
// emitters.
SoundListener *Class_002BE050::func_00172A60(PlacedInstance *instance) {
    SoundListener *listener = new SoundListener(instance);
    listener->InsertBefore(&D_002FD8C0);
    if (instance) {
        static_cast<Class_002BE110 *>(DefaultServer())->func_00172458(listener);
    }
    D_0029C314++;
    return listener;
}

// Every listener replaces the one before it, so the emitter ends up with the last.
void func_00172B20(SoundEmitter *emitter) {
    if (emitter->params.type == 0) {
        emitter->SetListener(0);
    } else {
        for (SoundListenerIterator it(&D_002FD8C0); !it.Done(); it.Advance()) {
            emitter->SetListener(it.Get());
        }
    }
}

// Use the group's own id for both halves of the new manager's tag.
Class_002C3040 *Class_002BE050::Slot22() {
    ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
    return new Class_002BE110(&record);
}

// The group ignores suspend.
void Class_002BE050::Slot12() {}

// The group ignores resume.
void Class_002BE050::Slot13() {}
