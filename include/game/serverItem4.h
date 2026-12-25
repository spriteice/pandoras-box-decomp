#ifndef GAME_SERVERITEM4_H
#define GAME_SERVERITEM4_H

#include "game/serverContext.h"

struct ServerItem4;
struct ScriptMirror;
typedef void (*ServerItemCallback)(ServerItem4 *);

extern ServerItem4 *D_0029BE04;

const unsigned int SCRIPT_WORD_COUNT = 4;
const unsigned int SCRIPT_BYTECODE = 1;
const unsigned int SCRIPT_RUN_ON_CREATE = 0x10;

struct ScriptCode;
extern "C" void func_0016F160(ScriptCode *script, const char *code);
extern "C" int func_0016F1D8(ScriptCode *script, const char *code, int arg2);

struct ScriptCode {
    const char *code;               // 0x0

    ScriptCode(const char *code) {
        func_0016F160(this, code);
    }
};

struct ScriptData {
    unsigned int unk0;              // 0x0
    unsigned int offsets[1];        // 0x4

    // Only a reference gives the original's operand order where the offset is
    // added to the base.
    const unsigned int &Offset(unsigned int index) const {
        return offsets[index];
    }
};

// SCRIPT_BYTECODE selects the code pointer in place of a native callback.
union ScriptEntryPoint {
    ServerItemCallback create;      // 0x0
    const char *code;               // 0x0
};

struct ScriptRecord : ItemHeader {
    ServerHeader **unk4;            // 0x4
    unsigned short unk8;            // 0x8
    unsigned short unkA;            // 0xA
    unsigned int unkC[SCRIPT_WORD_COUNT]; // 0xC
    ScriptEntryPoint entry;         // 0x1C
    unsigned short unk20;           // 0x20
    unsigned short options;         // 0x22
    char *unk24;                    // 0x24
    unsigned int unk28;             // 0x28
    unsigned int unk2C;             // 0x2C
};

struct AttachmentPart {
    char pad0[8];                   // 0x0
    int flags;                      // 0x8
    unsigned int count;             // 0xC
    char pad10[0x20];               // 0x10
    unsigned int offsets[1];        // 0x30

    int HasData() const;
    void *Data(unsigned int index);
};

// The common base of the objects linked by func_00117918.
struct Class_002BFA28 : RenderLink {
    char pad8[0x50];                // 0x8

    virtual ~Class_002BFA28();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4() = 0;
    virtual void Slot5() = 0;
    virtual void Slot6();
    virtual void Slot7();
};

extern "C" Class_002BFA28 *func_00107598(AttachmentNodeBase *node, void *data, int arg2);

// The list head belongs to the item. The links belong to the entries.
struct ItemWithList : HeaderItem {
    unsigned int unk20;             // 0x20
    ServerNodeHead *nodes;          // 0x24

    ItemWithList(ItemHeader *h) : HeaderItem(h), unk20(0), nodes(0) {}
    ~ItemWithList();
};

struct ServerItem4 : ItemWithList {
    unsigned short unk28;           // 0x28
    short unk2A;                    // 0x2A
    ServerItemCallback unk2C;       // 0x2C
    ServerItemCallback unk30;       // 0x30
    ServerItemCallback unk34;       // 0x34
    ServerItemCallback unk38;       // 0x38
    ServerItemCallback callback;    // 0x3C
    ScriptCode *script;             // 0x40
    unsigned short options;         // 0x44
    unsigned short unk46;           // 0x46
    int unk48;                      // 0x48
    ScriptMirror *unk4C;            // 0x4C
    char *unk50;                    // 0x50
    unsigned int unk54;             // 0x54
    unsigned int unk58;             // 0x58
    ServerItem3 *sub;               // 0x5C
    unsigned int unk60[SCRIPT_WORD_COUNT]; // 0x60

    ServerItem4(ScriptRecord *record);
    ~ServerItem4();
    void *DataAt(unsigned int index);

    void operator delete(void *) {}
};

// The server for the scripts of one wad.
struct Class_002C2B38 : ServerBase {
    char pad24[0x5C];               // 0x24
    ServerNodeListBase list;        // 0x80
    wadContext *wad;                // 0x88

    Class_002C2B38(const ServerRecord *record);
    virtual ~Class_002C2B38();
    virtual LinkedItem *Slot19(ItemHeader *header);
    virtual void Slot20();
    virtual void Slot21(LinkedItem *item);
    virtual void Slot22();
    virtual void Slot23();
    virtual int Slot24(LinkedItem *item);
    virtual int Slot25(LinkedItem *item);
    virtual void Slot26();
};

struct Class_002BDAB0 : Class_002C2B38 {
    Pool *items;                    // 0x8C

    Class_002BDAB0(const ServerRecord *record);
    virtual ~Class_002BDAB0();
    virtual void Slot3();
    virtual void Slot10();
    virtual void Slot14();
    virtual LinkedItem *Slot19(ItemHeader *header);
    virtual void Slot21(LinkedItem *item);
    virtual int Slot24(LinkedItem *item);
    virtual int Slot25(LinkedItem *item);
};

extern "C" wadContext *func_00132E38(ServerItem4 *item);

#endif
