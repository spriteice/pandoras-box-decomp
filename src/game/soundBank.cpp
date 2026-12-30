#include "game/soundBank.h"
#include "game/file.h"
#include "game/heap.h"
#include "game/libc.h"
#include "game/libkernl.h"
#include "game/pad.h"
#include "game/setting.h"
#include "game/snd.h"
#include "game/stdDynaString.h"
#include "game/stdDynaStringDB.h"
#include "game/unknown.h"
#include "game/wadManager.h"

const int SMPD_FILE_LOAD = 3;
const int SMPD_FILE_UNLOAD = 4;
const int SMPD_SOUND_START = 0xA;
const int SMPD_SOUND_UPDATE = 0xB;
const int SMPD_SOUND_STOP = 0xC;
const int SMPD_BANK_LOAD = 0xD;
const int SMPD_BANK_UNLOAD = 0xE;
const int SMPD_SOUND_ID = 0x13;
const int SMPD_SOUND_PAUSE = 0x18;
const int SMPD_UPDATE_NUMBER = 0x1A;

const int SOUND_REQUESTS_PER_UPDATE = 8;
const int DRIVER_FILE_MAX_SIZE = 0x19000;
const unsigned int BANK_READY_FOR_IDS = 0x2000;

// Keep the file available until the driver has finished with it.
void func_00172CC8(const ItemHeader *file, int freeAfter) {
    D_0029C388 = file;
    D_0029C38C = freeAfter;
    D_0029C804++;
    FlushCache(0);
}

// Release the file if the caller passed ownership.
void func_00172D08() {
    if (D_0029C38C) {
        func_0013DB98(const_cast<ItemHeader *>(D_0029C388));
    }
    D_0029C388 = 0;
    D_0029C804--;
}

// Replace the sound's initial id with the result from the driver.
void func_00172D50(int value, long user) {
    Sound *sound = (Sound *)user;
    sound->id.value = value;
}

// Move a finished or failed bank from the pending list to its server.
static inline void ReturnBank(SoundBank *bank) {
    ServerItemLink *link = bank;
    link->Unlink();
    bank->owner->banks.PushBack(bank);
}

// A failed load returns the bank to its server immediately.
void func_00172D60(int handle, long user) {
    SoundBank *bank = (SoundBank *)user;
    bank->handle = handle;
    if (handle) {
        bank->state = SOUND_BANK_HAS_HANDLE;
    } else {
        ReturnBank(bank);
        func_00172D08();
        bank->state = SOUND_BANK_FAILED;
        D_0029C390 = 0;
    }
}

// Queue the load. The request has its own place in the frame, after the key.
static inline void QueueBankLoad(const char *name, const SoundBankData *data, int value,
                                 SndCallback callback, long user) {
    SoundBankRequest request;
    strcpy(request.name, name);
    request.data = data;
    request.unk14 = value;
    func_0026CA90(SMPD, SMPD_BANK_LOAD, sizeof(request), &request, callback, user);
}

// Register the bank and each sound by name before asking the driver to load it.
// The two padded loops construct the array and then register the sounds.
SoundBank::SoundBank(const char *bankName, const SoundBankFile *file, Class_002BE470 *server) {
    count = 0;
    sounds = 0;
    handle = 0;
    owner = server;
    tag = SOUND_SERVER_TYPE;
    if (!strncmp(bankName, "SBK_", 4)) {
        bankName += 4;
    }
    func_0026B918();
    strcpy(name, bankName);
    char key[256];
    func_0028A2B0(key, "SB_%s", bankName);
    func_00175958()->func_00175B38(key, this);

    count = file->count;
    sounds = new Sound[count];
    handle = 0;
    for (int i = 0; i < file->count; i++) {
        Sound *sound = &sounds[i];
        sound->id.value = 0;
        sound->id.value |= (file->records[i].unk18 & 0x7FF) << 16;
        func_00175958()->func_00175B38(file->records[i].Name(), sound);
    }

    const SoundBankFile *bankFile = static_cast<const SoundBankFile *>(D_0029C388);
    const SoundBankData *data =
        (const SoundBankData *)&bankFile->records[bankFile->count];
    // Only the order shows this assert. The pending list's address comes
    // after the start of the data has been found.
    GAME_ASSERT();
    const SoundBankInfo *info = (const SoundBankInfo *)((const char *)data + data->offset);
    int value = info->unk2C;
    D_002FD8C8.PushBack(this);
    state = SOUND_BANK_LOADING;
    // Only the order shows this assert. The state is stored before the
    // address of the global holding the data is formed.
    GAME_ASSERT();
    D_0029C390 = data;
    // Only the order shows this assert. The callback arguments are set
    // up after the data pointer is stored.
    GAME_ASSERT();
    QueueBankLoad(name, data, value, func_00172D60, (long)this);
}

// Tell the driver to release a bank that has a handle.
SoundBank::~SoundBank() {
    if (handle) {
        func_0026C980(SMPD, SMPD_BANK_UNLOAD, handle, 0, 0, 0, 0);
    }
}

// The bank holds its sounds in file order.
Sound *SoundBank::SoundAt(int index) {
    return &sounds[index];
}

// Ask the driver for the id of one of the bank's sounds.
static inline void QueueSoundId(int handle, Sound *sound) {
    func_0026C9C8(SMPD, SMPD_SOUND_ID, handle, (sound->id.value >> 16) & 0x7FF, 0, 0, 0,
                  func_00172D50, (long)sound);
}

// Only the order shows the assert. The handle is masked before the compiler
// starts to form the address of the status pointer.
static inline const DriverBankStatus &BankStatus(int handle) {
    GAME_ASSERT();
    unsigned int slot = handle & 0xF;
    return D_0029BE50->banks[slot];
}

// Request up to eight ids per bank each update. Once every sound has been asked for,
// return the bank to its server.
void func_00173090() {
    for (SoundBankIterator it(&D_002FD8C8); it.More();) {
        SoundBank *bank = it.Get();
        it.Advance();
        switch (bank->state) {
        case SOUND_BANK_HAS_HANDLE:
            if (BankStatus(bank->handle).value & BANK_READY_FOR_IDS) {
                bank->state = SOUND_BANK_RESOLVING;
                D_0029C394 = 0;
            }
            break;
        case SOUND_BANK_RESOLVING:
            for (int i = 0; i < SOUND_REQUESTS_PER_UPDATE; i++) {
                if (D_0029C394 < bank->count) {
                    QueueSoundId(bank->handle, &bank->sounds[D_0029C394]);
                    D_0029C394++;
                } else {
                    func_00172D08();
                    D_0029C390 = 0;
                    ReturnBank(bank);
                    bank->state = SOUND_BANK_READY;
                    D_0029C394 = -1;
                    break;
                }
            }
            break;
        }
    }
}

// Have the driver load the file. For a file that is too large it only releases the
// pending slot.
SoundDriverFile::SoundDriverFile(const WadEntry *entry, const ItemHeader *file) {
    tag = SOUND_SERVER_TYPE | (SOUND_DRIVER_FILE_KIND << 16);
    // Only the order shows this assert. The tag is stored before the two links.
    GAME_ASSERT();
    strcpy(name, entry->name);
    index = -1;
    if (entry->size <= DRIVER_FILE_MAX_SIZE) {
        func_0026C9C8(SMPD, SMPD_FILE_LOAD, (int)this, (int)file, entry->size, 0, 0,
                      func_00173398, (unsigned int)this);
    } else {
        func_00172D08();
    }
    // The label after the branches is padded.
    GAME_ASSERT();
}

// Clear the first word of the file's slot and tell the driver to release it.
SoundDriverFile::~SoundDriverFile() {
    if (index >= 0) {
        D_0029C398[index].unk0 = 0;
        func_0026C980(SMPD, SMPD_FILE_UNLOAD, index, 0, 0, 0, 0);
    }
}

// Keep the index from the driver and release the pending file slot.
void func_00173398(int index, long user) {
    SoundDriverFile *file = (SoundDriverFile *)user;
    file->index = index;
    func_00172D08();
}

// Find the driver's files in the status block.
void func_001733C0() {
    D_0029C398 = D_0029BE50->driverFiles;
}

// Keep the lowest nonzero value the driver reports in each word.
void func_001733D8() {
    if (D_0029C398) {
        int first = D_0029BE50->unk270;
        int second = D_0029BE50->unk274;
        // The label between the two tests is padded, and both words are read before it.
        GAME_ASSERT();
        if (first && first < D_0029C39C) {
            D_0029C39C = first;
        }
        if (second && second < D_0029C3A0) {
            D_0029C3A0 = second;
        }
    }
}

// Compare the bank bits of the id with the current occupant of its slot.
int func_00173430(const SoundId *id) {
    if (!id->value) {
        return 1;
    }
    if (id->value == SOUND_ID_INVALID) {
        return 0;
    }
    return ((id->value >> 4) & 0xFFF) == (D_0029BE50->banks[id->value & 0xF].value & 0xFFF);
}

// The driver's reply to the number sent at the start of an update.
void func_00173480(int result, long) {
    D_0029C3A8 = result;
}

// The reply to the number sent at the end of an update. It clears the first.
void func_00173490(int result, long) {
    D_0029C3B0 = result;
    D_0029C3A8 = 0;
}

// The id comes later from the driver.
Sound::Sound(unsigned int kind) {
    tag = SOUND_SERVER_TYPE | (kind << 16);
    id.value = 0;
}

// Keep the name's hash. The sound is looked up when it is needed.
SoundReference::SoundReference(const char *name) : Sound(SOUND_REFERENCE_KIND) {
    sound = 0;
    hash = func_00175780(name, 0);
}

bool func_00173510(const Sound *sound) {
    return sound->IsType(SOUND_REFERENCE_KIND);
}

// Test the id even if the lookup fails.
bool func_00173528(Sound *sound) {
    if (func_00173510(sound)) {
        func_00173570(static_cast<SoundReference *>(sound));
    }
    return sound->id.Loops();
}

// A zero id passes the bank check too. If the cache is stale, clear both
// fields before searching the wads by name hash.
int func_00173570(SoundReference *reference) {
    if (reference->sound) {
        if (!func_00173430(&reference->id)) {
            reference->id.value = 0;
            reference->sound = 0;
        }
        if (reference->sound) {
            return 1;
        }
    }
    for (wadContext *wad = func_00187A08(WadManager()); wad; wad = func_00187A28(WadManager())) {
        Sound *found = static_cast<Sound *>(wad->m_db->func_00175AD8(reference->hash));
        if (found && found->Type() == SOUND_KIND) {
            reference->sound = found;
            reference->id = found->id;
            return 1;
        }
    }
    return 0;
}

// Start idle with the supplied id and no driver handle.
PlayingSound::PlayingSound(const Sound *sound) : ServerItemBase(sound->tag) {
    state = SOUND_IDLE;
    waiting = 0;
    soundFlags = 0;
    id = sound->id;
    func_0028943C(&params, 0, sizeof(params));
}

// The server frees the list node before this call and the sound after it.
PlayingSound::~PlayingSound() {}

// Only the order shows the assert. The return address is saved before the
// sound pointer is copied.
void func_00173718(PlayingSound *playing) {
    GAME_ASSERT();
    if (!func_00173430(&playing->id)) {
        playing->id.value = SOUND_ID_INVALID;
    } else {
        playing->state = SOUND_START;
        if (playing->id.Loops()) {
            playing->soundFlags |= SOUND_RESTART;
        }
    }
}

// Start with another sound's id.
void func_00173778(PlayingSound *playing, SoundId id) {
    playing->id = id;
    func_00173718(playing);
}

// A reference that no loaded wad resolves starts nothing.
void func_00173798(PlayingSound *playing, const Sound *sound) {
    if (!func_00173510(sound) ||
        func_00173570(static_cast<SoundReference *>(const_cast<Sound *>(sound)))) {
        func_00173778(playing, sound->id);
    }
}

// The assert pads the join after the stop in both Slot3 and Slot24.
static inline void QueueStop(unsigned int handle, int now) {
    GAME_ASSERT();
    func_0026C980(SMPD, SMPD_SOUND_STOP, handle, now, 0, 0, 0);
}

void func_001737F8(PlayingSound *playing) {
    if (playing->params.handle) {
        QueueStop(playing->params.handle, 1);
        playing->params.handle = 0;
        playing->state = SOUND_IDLE;
    }
}

// Only the order shows the assert. The flags are read before the driver
// arguments are set up.
void func_00173848(PlayingSound *playing) {
    GAME_ASSERT();
    playing->soundFlags |= SOUND_PAUSED;
    func_0026C980(SMPD, SMPD_SOUND_PAUSE, playing->params.handle, 1, 0, 0, 0);
}

// The same order as in func_00173848 shows the assert.
void func_00173890(PlayingSound *playing) {
    GAME_ASSERT();
    playing->soundFlags &= ~SOUND_PAUSED;
    func_0026C980(SMPD, SMPD_SOUND_PAUSE, playing->params.handle, 0, 0, 0, 0);
}

// Keep the driver's handle and allow the next request.
void func_001738D8(int handle, long user) {
    PlayingSound *playing = (PlayingSound *)user;
    // Only the order shows the assert. The update number is cleared before the handle is stored.
    GAME_ASSERT();
    playing->waiting = 0;
    playing->params.handle = handle;
}

// The pool starts empty and grows on the current heap. Clearing bit 0x20 keeps the manager's
// Slot12 from setting the skip flag on this server.
Class_002BE470::Class_002BE470(const ServerRecord *record) : Class_002BFC10(record) {
    pool = func_0013D910(func_0013E090(), sizeof(PlayingSound), 0, 16,
                         ALLOCATION_ALIGNMENT);
    flags &= ~0x20;
}

// Free every sound, bank and driver file the server still has.
Class_002BE470::~Class_002BE470() {
    while (!sounds.Empty()) {
        Slot21(static_cast<Class_002C0978 *>(sounds.First()));
    }
    for (SoundBankIterator it(&banks); it.More();) {
        SoundBank *bank = it.Get();
        it.Advance();
        delete bank;
    }
    banks.Reset();
    for (SoundDriverFileIterator it(&driverFiles); it.More();) {
        SoundDriverFile *file = it.Get();
        it.Advance();
        delete file;
    }
    driverFiles.Reset();
}

// Make a playing sound from a sound, a reference to one or the first sound of a bank.
ServerItem *Class_002BE470::Slot19(ItemHeader *header) {
    ServerItem *item = 0;
    switch (header->Type()) {
    case SOUND_BANK_KIND:
        header = static_cast<SoundBank *>(header)->SoundAt(0);
        // Fall through.
    case SOUND_KIND:
    case SOUND_REFERENCE_KIND:
        if (void *memory = func_0013DA10(pool)) {
            PlayingSound *playing = new (memory) PlayingSound(static_cast<Sound *>(header));
            item = playing->AsItem();
        }
        break;
    }
    if (item) {
        sounds.PushBack(item);
    }
    return item;
}

// The id is copied to the stack only after the loop bit has been tested.
static inline bool IsCurrent(SoundId id) {
    return func_00173430(&id);
}

// Restart a looping sound if its id still belongs to the bank in that slot.
int Class_002BE470::Slot25(Class_002C0978 *item) {
    PlayingSound *playing = PlayingSound::FromItem(item);
    bool restart = playing->id.Loops() && IsCurrent(playing->id);
    if (restart) {
        func_00173778(playing, playing->id);
    }
    return 1;
}

// Poll until the sound's callback clears waiting or the last closing reply
// matches the update sent. Drop the handle even when no stop is sent.
int Class_002BE470::Slot24(Class_002C0978 *item) {
    PlayingSound *playing = PlayingSound::FromItem(item);
    if (playing->params.handle) {
        while (playing->waiting) {
            // Without this assert the compiler keeps both addresses in registers across
            // the call. The original forms them again on each pass.
            GAME_ASSERT();
            if (D_0029C3AC == D_0029C3B0) {
                break;
            }
            func_0026B918();
        }
        // The assert pads the label after the wait. The emitter sets 0x800
        // for its flag 0x40. Slot3 sends it as bit 0 of the start flags.
        GAME_ASSERT();
        bool stop = playing->id.Loops() || playing->state == SOUND_STOP ||
                    (playing->soundFlags & 0x800);
        if (stop) {
            QueueStop(playing->params.handle, 0);
        }
        playing->params.handle = 0;
        playing->state = SOUND_IDLE;
    }
    return 1;
}

// The manager calls this before it decrements starts. Leave the sounds linked.
void Class_002BE470::func_00173E30() {
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        Slot24(it.Get());
    }
}

// Free the sound's node and return the sound to the pool.
void Class_002BE470::Slot21(Class_002C0978 *item) {
    PlayingSound *playing = PlayingSound::FromItem(item);
    sounds.Remove(item);
    playing->~PlayingSound();
    func_0013DB18(pool, playing);
}

static inline short Louder(short a, short b) {
    return a < b ? b : a;
}

// The largest positive channel volume, or zero if neither is positive.
static inline short MaxVolume(const PlayingSound *playing) {
    short most = 0;
    for (int i = 0; i < 2; i++) {
        most = Louder(most, playing->params.volume[i]);
    }
    return most;
}

// Start, update and stop the active sounds. One that still waits for the driver's reply is
// left for a later update.
void Class_002BE470::Slot3() {
    // Only the walk over the bank links remains.
    for (SoundBankIterator it(&banks); it.More(); it.Advance()) {
    }
    ManagerIterator it(first);
    while (!it.Done()) {
        PlayingSound *playing = PlayingSound::FromItem(it.Get());
        it.Advance();
        if (playing->flags & SERVER_ITEM_SKIP_UPDATE) {
            continue;
        }
        if (playing->flags & 3) {
            Slot8(playing->AsItem());
            continue;
        }
        if (!func_00173430(&playing->id)) {
            playing->id.value = 0;
            continue;
        }
        short volume = MaxVolume(playing);
        bool audible = volume > 0 ||
                       (playing->soundFlags & SOUND_PLAY_WHEN_SILENT);
        if (playing->waiting) {
            D_0029C3B4++;
            continue;
        }
        if (!playing->params.handle && (playing->soundFlags & SOUND_RESTART) && audible) {
            playing->state = SOUND_START;
        }
        if (playing->params.handle) {
            if (!audible && playing->state == SOUND_PLAYING) {
                playing->state = SOUND_STOP;
            }
            if (playing->params.handle && playing->state != SOUND_IDLE &&
                (playing->state == SOUND_START || playing->state == SOUND_STOP || !audible)) {
                if (playing->state != SOUND_STOPPING) {
                    QueueStop(playing->params.handle, 0);
                    playing->params.handle = 0;
                }
            }
        }
        switch (playing->state) {
        case SOUND_IDLE:
            break;
        case SOUND_START:
            if (audible && func_00173430(&playing->id)) {
                unsigned int flags = 0;
                if (playing->soundFlags & SOUND_PAUSED) {
                    flags = 2;
                }
                if (playing->soundFlags & 0x800) {
                    flags |= 1;
                }
                playing->waiting = D_0029C3A4;
                playing->params.handle = SOUND_HANDLE_PENDING;
                // The id is read before the parameters are copied.
                SoundId id = playing->id;
                SoundStartRequest request;
                request.params = playing->params;
                request.id = id;
                request.flags = flags;
                func_0026CA90(SMPD, SMPD_SOUND_START, sizeof(request), &request,
                              func_001738D8, (long)playing);
                playing->state = SOUND_PLAYING;
                if (!playing->id.Loops()) {
                    playing->soundFlags &= ~SOUND_RESTART;
                }
            } else if (!(playing->soundFlags & SOUND_RESTART)) {
                playing->state = SOUND_IDLE;
            }
            break;
        case SOUND_STOP:
            playing->state = SOUND_STOPPING;
            // Fall through.
        case SOUND_PLAYING:
        case SOUND_STOPPING:
            if (!playing->params.handle) {
                playing->state = SOUND_IDLE;
            } else {
                playing->waiting = D_0029C3A4;
                func_0026CA90(SMPD, SMPD_SOUND_UPDATE, sizeof(playing->params),
                              &playing->params, func_001738D8, (long)playing);
                playing->params.dirty = 0;
            }
            break;
        }
    }
}

// Make a bank or a driver file. The file stays in the pending slot until the driver is
// done with it, and is not freed then.
ItemHeader *Class_002BE470::Slot10(WadEntry *entry, const ItemHeader *data) {
    switch (data->Type()) {
    case SOUND_BANK_KIND:
    case 3: {
        entry->MarkIfAllocated();
        func_00172CC8(data, 0);
        // The name's address is formed before the allocation.
        const char *name = entry->name;
        return new SoundBank(name, static_cast<const SoundBankFile *>(data), this);
    }
    case SOUND_DRIVER_FILE_KIND: {
        entry->MarkIfAllocated();
        func_00172CC8(data, 0);
        SoundDriverFile *file = new SoundDriverFile(entry, data);
        driverFiles.PushBack(file);
        return file;
    }
    }
    return 0;
}

// Allocate a sound server from its record.
Class_002C0978 *Class_002BE390::Slot19(ItemHeader *header) {
    return new Class_002BE470(static_cast<ItemServerRecord *>(header));
}

// Let the virtual destructor free the server.
void Class_002BE390::Slot21(Class_002C0978 *server) {
    delete server;
}

// The same as in the base, but the original has a copy of its own.
int Class_002BE390::Slot23(Class_002C0978 *server) {
    return Class_002C3040::Slot23(server);
}

// Stop the server's sounds before the base counts the stop.
int Class_002BE390::Slot24(Class_002C0978 *server) {
    static_cast<Class_002BE470 *>(server)->func_00173E30();
    return Class_002C3040::Slot24(server);
}

// Send the sound mode only when it changes. The assert at entry keeps the register
// saves ahead of the load and pads the label after the test.
void func_001746D8(int mode) {
    GAME_ASSERT();
    if (D_0029C44C != mode) {
        func_0026BD58(mode);
        D_0029C44C = mode;
        D_0029C448 = mode;
    }
}

int func_00174728(int index) {
    return D_00334F20[index];
}

// Make the next group update recalculate the driver volumes.
void func_00174740(int index, int scale) {
    D_00334F20[index] = scale;
    D_0029C48C = 1;
}

// Add the remaining sound settings beside those of func_00172778.
void func_00174768() {
    func_0017E6E0(D_0029C490);
    func_00172778(D_0029C490);
    func_0017E528(D_0029C490);
    func_0017DDB0(D_0029C490, "Underwater Volume Scale", &soundUnderwaterVolumeScale);
    func_0017DDB0(D_0029C490, "Underwater Pitch Offset", &soundUnderwaterPitchOffset);
    func_0017DDB0(D_0029C490, "Underwater Music Vol Scale", &soundUnderwaterMusicVolScale);
    func_0017DB30(D_0029C490, "Underwater Tween Time", &soundUnderwaterTweenTime);
    func_0017DB30(D_0029C490, "Mic Max Distance", &soundMicMaxDistance);
    func_0017DB30(D_0029C490, "Mic Boom Ratio", &soundMicBoomRatio);
}

// Read the 15 group volumes from the driver. D_0029C48C starts set,
// so the first update sends even those whose volume is zero.
Class_002BE2D0::Class_002BE2D0(const ServerGroupRecord *record) : Class_002C2F80(record) {
    D_0029C4AC = this;
    func_0026BDE0(1);
    func_0026C728(1, 0);
    func_0026C728(2, 4);
    func_0026BDA0(1, 0x18, 0x2F);
    func_0026BDA0(2, 0x18, 0x2F);
    func_0026BDA0(3, 0x18, 0x2F);
    func_0026BDA0(7, 0x18, 0x2F);
    func_0026BDA0(8, 0x18, 0x2F);
    func_0026BDA0(0xE, 0x18, 0x2F);
    func_001746D8(SOUND_MODE_STEREO);
    D_00334F18.value = 8000;
    D_00334F18.sent = 0;
    for (int i = 0; i < 3; i++) {
        D_00334F20[i] = SOUND_SCALE_ONE;
    }
    for (int i = 0; i < SOUND_FADE_COUNT; i++) {
        D_00334E98.current.level[i] = func_0026BD28(i);
        D_003049B0[i].state = SOUND_FADE_NONE;
        D_003049B0[i].time = 0.0f;
        D_003049B0[i].duration = 0.0f;
    }
    D_00334E98.current.level[SOUND_GROUP_BASE_REVERB] = 8000.0f;
    for (int i = 0; i < SOUND_GROUP_COUNT; i++) {
        D_00334E98.sent.level[i] = 0.0f;
    }
    func_001733C0();
}

// Wait for driver command 1 before destroying the base group.
Class_002BE2D0::~Class_002BE2D0() {
    func_0026BB30();
}

// Use the group's own id for both halves of the new manager's tag.
Class_002C3040 *Class_002BE2D0::Slot22() {
    ServerGroupRecord record(id, unk18, unk14, unkCC, unkD0);
    return new Class_002BE390(&record);
}

// Keep the driver's reply to one of the group update's queries.
void func_00174D10(int result, long user) {
    D_00334F30[(int)user] = result;
}

// Queue bank requests, then send the same update number before the group
// volumes and after the manager update and the five queries.
void Class_002BE2D0::Slot3() {
    D_0029C3B4 = 0;
    func_0026B918();
    func_0026C5E8();
    func_00173090();
    D_0029C3A4++;
    if (D_0029C3A4 > 0xFF) {
        D_0029C3A4 = 1;
    }
    func_0026C9C8(SMPD, SMPD_UPDATE_NUMBER, D_0029C3A4, 0, 0, 0, 0, func_00173480, 0);
    func_001733D8();
    func_0026C980(SMPD, 2, D_0032ED58, 0, 0, 0, 0);
    unsigned int fadedOut = 0;
    for (int i = 0; i < SOUND_FADE_COUNT; i++) {
        SoundFade *fade = &D_003049B0[i];
        // Each call advances an active fade by a fixed step, even during movie playback.
        float step = 1.0f / 60.0f;
        bool changed = false;
        switch (fade->state) {
        case SOUND_FADE_NONE:
        case SOUND_FADE_OUT_DONE:
            break;
        case SOUND_FADE_OUT:
            fade->time += step;
            if (fade->time > fade->duration) {
                fade->state = SOUND_FADE_OUT_DONE;
                fadedOut |= 1 << i;
            }
            changed = true;
            break;
        case SOUND_FADE_IN:
            fade->time -= step;
            if (fade->time <= 0.0f) {
                fade->state = SOUND_FADE_NONE;
            }
            changed = true;
            break;
        }
        if (D_00334E98.current.level[i] != D_00334E98.sent.level[i]
            || D_0029C48C || changed) {
            int volume = (int)D_00334E98.current.level[i];
            D_00334E98.sent.level[i] = D_00334E98.current.level[i];
            volume = volume * D_00334F20[D_0029C3F8[i]] >> 10;
            // No zero check. Duration stays zero until this group first fades out.
            func_0026BCF0(i, (int)(volume * (1.0f - fade->time / fade->duration)));
        }
    }
    if (fadedOut) {
        // The padded join shows the assert. It also matches just after the call.
        GAME_ASSERT();
        // func_00175148 sends 0 with the returning groups and clears their bits.
        func_0026C980(SMPD, 0x10, 1, fadedOut, 0, 0, 0);
        D_0029C4B0 |= fadedOut;
    }
    D_0029C48C = 0;
    if (!D_0029C4B0 && D_00334F18.value != D_00334F18.sent) {
        func_0026C760(2, D_00334F18.value, D_00334F18.value);
        D_00334F18.sent = D_00334F18.value;
    }
    Class_002C2F80::Slot3();
    func_0026BEF8(0, func_00174D10, 0);
    func_0026BEF8(1, func_00174D10, 1);
    func_0026BB68(func_00174D10, 2);
    func_0026C7E0(func_00174D10, 3);
    func_0026C818(func_00174D10, 4);
    if (D_0029C448 != D_0029C44C) {
        func_001746D8(D_0029C448);
    }
    D_0029C3AC = D_0029C3A4;
    func_0026C9C8(SMPD, SMPD_UPDATE_NUMBER, D_0029C3A4, 0, 0, 0, 0, func_00173490, 0);
    if (PadAt(1).Pressed(PAD_SELECT) || PadAt(1).Pressed(PAD_START)) {
        func_0026C980(SMPD, 0x12, 0, 0, 0, 0, 0);
    }
    func_0026C5F8();
}

// Reverse or start the fades.
void func_00175148(int fadeOut, int mask) {
    if (!fadeOut) {
        mask = ~mask;
    }
    int returning = 0;
    for (int i = 0; i < SOUND_FADE_COUNT; i++) {
        float duration = D_0029C450[i];
        int bit = 1 << i;
        SoundFade *fade = &D_003049B0[i];
        if (mask & bit) {
            if (fade->state == SOUND_FADE_NONE || fade->state == SOUND_FADE_IN) {
                fade->duration = duration;
                fade->state = SOUND_FADE_OUT;
            }
        } else {
            switch (fade->state) {
            case SOUND_FADE_NONE:
            case SOUND_FADE_IN:
                break;
            case SOUND_FADE_OUT_DONE:
                fade->duration = duration;
                fade->time = duration;
                fade->state = SOUND_FADE_IN;
                returning |= bit;
                break;
            case SOUND_FADE_OUT:
                fade->state = SOUND_FADE_IN;
                break;
            }
        }
    }
    if (returning) {
        func_0026C980(SMPD, 0x10, 0, returning, 0, 0, 0);
        D_0029C4B0 &= ~returning;
    }
}

unsigned int func_00175258(unsigned int mask) {
    return D_0029C4B0 & mask;
}

Sound *func_00175268(unsigned int hash) {
    Sound *sound = static_cast<Sound *>(func_0017A700(hash));
    if (!sound) {
        sound = new SoundReference(hash);
        func_00175958()->func_00175BA0(hash, sound);
    }
    // The join after insertion is padded. An assert before the null test also matches.
    GAME_ASSERT();
    return sound;
}

Sound *func_001752E8(const char *name) {
    Sound *sound = static_cast<Sound *>(func_0017A658(name));
    if (!sound) {
        sound = new SoundReference(SoundName(name).text);
        func_00175958()->func_00175B38(name, sound);
    }
    // The join after insertion is padded. An assert before the null test also matches.
    GAME_ASSERT();
    return sound;
}

// The group ignores suspend.
void Class_002BE2D0::Slot12() {}

// The group ignores resume.
void Class_002BE2D0::Slot13() {}
