#ifndef GAME_IOP_H
#define GAME_IOP_H

// A module for the I/O processor and its arguments, or null.
struct IopModule {
    const char *name;               // 0x0
    const char *args;               // 0x4
};

const unsigned int IOP_MODULE_COUNT = 8;
// The initialiser fills this table.
extern IopModule D_002FD970[IOP_MODULE_COUNT];
// Whether the disc drive was ready at the start.
extern int D_0029C5F8;

// Library functions the start of the I/O processor calls. The two with an
// address for a name are not identified yet.
extern "C" {
int sceCdInit(int mode);
int sceCdMmode(int media);
int sceCdReadDvdDualInfo(int *dualLayer, unsigned int *layerStart);
int sceChk01(unsigned int *value);
int sceFsReset(void);
int sceSifInitIopHeap(void);
int sceSifLoadFileReset(void);
int sceSifLoadModule(const char *path, int size, const char *args);
int sceSifRebootIop(const char *path);
int sceSifSyncIop(void);
void func_00296C48(int mode);
int func_0027AD00(void);
int func_0027C100(int mode);

// Load a module and start it with the arguments.
void func_0017BBC8(const char *name, const char *args);
// Restart the I/O processor from the disc and load the modules.
void func_0017BC80(void);
}

#endif
