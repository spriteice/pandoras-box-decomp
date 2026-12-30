#include "game/file.h"
#include "game/iop.h"
#include "game/startup.h"

const int CD_MEDIA_DVD = 2;

static inline bool OnDisc() {
    return func_0017AA78() == 0;
}

void func_0017BBC8(const char *name, const char *args) {
    int size = args ? strlen(args) + 1 : 0;
    bool onDisc = OnDisc();
    char path[FILE_PATH_CAPACITY];
    char *devicePath;
    if (OnDisc()) {
        devicePath = func_0017AC88(name);
    } else {
        func_0028A2B0(path, "IOP_MOD/%s", name);
        devicePath = func_0017AC88(path);
    }
    while (sceSifLoadModule(devicePath, size, args) < 0 && onDisc) {
    }
}

static inline void ReadDualLayer() {
    while (!sceCdReadDvdDualInfo(&D_003053D0.dualLayer, &D_003053D0.layerStart)) {
        func_0028A0C8("sceCdReadDvdDualInfo function fail\n");
    }
}

void func_0017BC80(void) {
    bool onDisc = OnDisc();
    func_00296C48(0);
    D_0029C5F8 = sceCdInit(0) != 0;
    sceCdMmode(CD_MEDIA_DVD);
    if (onDisc) {
        char *path = func_0017AC88("IOPRP300.IMG");
        while (!sceSifRebootIop(path)) {
        }
        while (!sceSifSyncIop()) {
        }
        sceCdInit(0);
        sceCdMmode(CD_MEDIA_DVD);
        ReadDualLayer();
        func_00296C48(0);
        sceFsReset();
        sceSifLoadFileReset();
    } else {
        ReadDualLayer();
    }
    sceSifInitIopHeap();
    for (unsigned int i = 0; i < IOP_MODULE_COUNT; i++) {
        func_0017BBC8(D_002FD970[i].name, D_002FD970[i].args);
    }
    func_0027AD00();
    func_0027C100(0);
    int result = sceChk01(&D_0029C4E0);
    D_0029C4DC = result;
    func_001389D8();
}
