#include "game/soundBank.h"
#include "game/heap.h"
#include "game/libc.h"
#include "game/libkernl.h"
#include "game/snd.h"
#include "game/stdDynaStringDB.h"

const int SMPD_BANK_LOAD = 0xD;
const int SMPD_BANK_UNLOAD = 0xE;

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

// A failed load returns the bank to its server immediately.
void func_00172D60(int handle, long user) {
    SoundBank *bank = (SoundBank *)user;
    bank->handle = handle;
    if (handle) {
        bank->state = 2;
    } else {
        ServerItemLink *link = bank;
        link->Unlink();
        bank->owner->banks.PushBack(bank);
        func_00172D08();
        bank->state = 5;
        D_0029C390 = 0;
    }
}

// Queue the load. The request has its own place in the frame, after the key.
static inline void QueueBankLoad(const char *name, const SoundBankData *data, int value,
                                 SndCallback callback, long user) {
    SoundBankRequest request;
    func_00289910(request.name, name);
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
    tag = SOUND_TYPE;
    if (!strncmp(bankName, "SBK_", 4)) {
        bankName += 4;
    }
    func_0026B918();
    func_00289910(name, bankName);
    char key[256];
    func_0028A2B0(key, "SB_%s", bankName);
    func_00175B38(func_00175958(), key, this);

    count = file->count;
    sounds = new Sound[count];
    handle = 0;
    for (int i = 0; i < file->count; i++) {
        Sound *sound = &sounds[i];
        sound->id.value = 0;
        sound->id.value |= (file->records[i].unk18 & 0x7FF) << 16;
        func_00175B38(func_00175958(), file->records[i].Name(), sound);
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
    state = 1;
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
