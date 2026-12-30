#ifndef GAME_IOP_H
#define GAME_IOP_H

// A module name and an optional argument string.
struct IopModule {
    const char *name;               // 0x0
    const char *args;               // 0x4
};

const unsigned int IOP_MODULE_COUNT = 8;
// The initialiser fills this table.
extern IopModule D_002FD970[IOP_MODULE_COUNT];
// True if the first sceCdInit returned nonzero. Rebooting does not update it.
extern bool D_0029C5F8;

// Library calls used during IOP startup.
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
// Initialise SIF RPC and install its command handlers.
void func_00296C48(int mode);
// Bind the libdbc RPC services and check the module version.
int func_0027AD00(void);
// Create the memory card library's semaphores and worker thread.
int func_0027C100(int mode);

// Load a module and start it with the arguments.
void func_0017BBC8(const char *name, const char *args);
// Reboot the IOP in disc mode. Load the modules in either mode.
void func_0017BC80(void);
}

#endif
