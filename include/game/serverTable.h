#ifndef GAME_SERVERTABLE_H
#define GAME_SERVERTABLE_H

#include "game/serverFactory.h"
#include "game/soundEmitter.h"

// Server 0, the root. It makes the server of type 5 and pauses or resumes every
// server linked to it.
struct Class_002C0898 : RegisteredManager {
    unsigned int pause;             // 0x30  a request, carried out by func_0017A830
    unsigned int resume;            // 0x34  the same

    Class_002C0898(const ServerRecord *record)
        : RegisteredManager(record), pause(0), resume(0) {}
    virtual ~Class_002C0898() {}
    // Update a server.
    virtual void Slot7(ServerItem *item) {
        static_cast<Class_002C0978 *>(item)->Slot3();
    }
    // Make a server straight from the file and link it. The wad entry's result is the
    // server itself, not a record as in the other classes.
    virtual ItemHeader *Slot10(WadEntry *, const ItemHeader *data) {
        ServerItem *server = Slot5(const_cast<ItemHeader *>(data));
        Slot6(server);
        return reinterpret_cast<ItemHeader *>(server);
    }
    virtual void Slot12() {
        for (ManagerIterator it(first); !it.Done(); it.Advance()) {
            it.Get()->Slot12();
        }
        pause = 0;
        D_0032EC50 = 1;
    }
    virtual void Slot13() {
        for (ManagerIterator it(first); !it.Done(); it.Advance()) {
            it.Get()->Slot13();
        }
        resume = 0;
        D_0032EC50 = 0;
    }
    virtual ServerItem *Slot19(ItemHeader *header);
    // Free the storage only. The original does not run the destructor.
    virtual void Slot21(Class_002C0978 *server) {
        ::operator delete(server);
    }
    // Set up the new server.
    virtual int Slot22(Class_002C0978 *server, ItemHeader *) {
        server->Slot2();
        return 1;
    }
};

// The record of server 0, filled by the static initialiser.
extern ServerRecord D_002FD8E8;

extern "C" {
// Empty the table and make server 0.
void func_0017A398(void);
// Pause or resume if requested, then update the server of type 5.
void func_0017A830(void);
void func_0017A8B8(void);
// Called once by main. Makes the server table and sets the NTSC mode.
void func_0017A910(void);
}

#endif
