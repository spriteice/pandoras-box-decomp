#include "game/wadBuffer.h"
#include "game/camera.h"
#include "game/serverManager.h"
#include "game/serverTypes.h"

const int WAD_NAME_SIZE = 24;
// The size in a WadEntry, written once the payload is complete.
const int WAD_SIZE_OFFSET = 4;
const int WAD_NAME_OFFSET = 8;
// Type 30 uses the tag at the start of the payload. With no payload
// the handler looks up the header by name.
const unsigned int HEADER_ENTRY_TYPE = 30;
const unsigned int NAME_BUFFER_SIZE = 32;
const unsigned int ENTRY_BUFFER_SIZE = 2048;
// The two entry types around the entries of a group, see wadEntry.cpp.
const unsigned int GROUP_START_ENTRY_TYPE = 40;
const unsigned int GROUP_END_ENTRY_TYPE = 50;

// Round the payload size up to a multiple of 16 after the handler has run.
// This calculation is unsigned. SoundDriverFile compares the size as a signed int.
static inline unsigned int RoundUp(unsigned int size) {
    return (size + 15) & ~15;
}

int func_0017C628(WadEntry *entry, const void *payload) {
    WadHandler handler = func_001863B8(entry->type);
    if (handler) {
        handler(entry, payload);
    }
    return RoundUp(entry->size) + sizeof(WadEntry);
}

void func_0017C688(const char *name) {
    // The original also copies this when it gets no name, and nothing fills it.
    char empty[WAD_NAME_SIZE];
    if (!name) {
        name = empty;
    }
    char *out = D_00304714 + D_00304718;
    for (int i = 0; i < WAD_NAME_SIZE; i++) {
        out[i] = name[i];
    }
    D_00304718 += WAD_NAME_SIZE;
    D_00304710 += WAD_NAME_SIZE;
}

void func_0017C6F0(const char *name, unsigned int type, unsigned int flags) {
    D_00304718 = 0;
    AppendShort(type);
    AppendShort(flags);
    AppendInt(0);
    func_0017C688(name);
    D_00304710 = 0;
}

void func_0017C768(const char *name, unsigned int type, unsigned int flags) {
    func_0017C6F0(name, type, flags);
    func_0017C808();
}

void func_0017C790(const char *name, unsigned int type, unsigned int id, unsigned int flags) {
    func_0017C6F0(name, HEADER_ENTRY_TYPE, flags);
    AppendShort(type);
    AppendShort(id);
}

void func_0017C808(void) {
    D_00304718 = WAD_SIZE_OFFSET;
    AppendInt(D_00304710);
    func_0017C628((WadEntry *)D_00304714, D_00304714 + sizeof(WadEntry));
}

// The place of the string among the constants shows that something
// before func_0017C860 holds it.
static inline void StartGroup() {
    func_0017C768("GroupStart", GROUP_START_ENTRY_TYPE, 0);
}

void func_0017C860(const char *name, float f1, float f2, float f3, float f4, float f5,
                   float f6, float f7, float f8, float f9, float f10, int value30, int partCount) {
    char text[NAME_BUFFER_SIZE];
    const char *prefix = "MAT_";
    strcpy(text, prefix);
    strcat(text, name);
    // Only the order shows the assert. Without it the compiler sets up
    // the destination of strcat before the source.
    GAME_ASSERT();
    func_0017C790(text, MATERIAL_SERVER_TYPE, 0, 6);
    AppendInt(0);
    AppendFloat(f1);
    AppendFloat(f2);
    AppendFloat(f3);
    AppendFloat(f9);
    AppendFloat(f5);
    AppendFloat(f6);
    AppendFloat(f7);
    AppendFloat(f8);
    AppendFloat(f4);
    AppendFloat(f10);
    AppendInt(value30);
    AppendInt(partCount);
}

void func_0017CA38(const char *name, unsigned int setHigh, unsigned int setLow,
                   unsigned int keepHigh, unsigned int keepLow, unsigned int flags,
                   float f1, float f2, float f3, float f4, float f5) {
    AppendInt(setLow);
    AppendInt(setHigh);
    AppendInt(keepLow);
    AppendInt(keepHigh);
    func_0017C688(name);
    AppendFloat(f1);
    AppendFloat(f2);
    AppendFloat(f3);
    AppendFloat(f4);
    AppendFloat(f5);
    AppendInt(flags);
}

void func_0017CBD0(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic) {
    func_0017C790(name, type, id, 0);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    func_0017C808();
}

void func_0017CCB8(const char *name, unsigned int type, unsigned int id, unsigned int value8,
                   unsigned int valueC, unsigned int magic, unsigned int value14,
                   unsigned int value18) {
    func_0017C790(name, type, id, 0);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    AppendInt(value14);
    AppendInt(value18);
    func_0017C808();
}

void func_0017CE00(const char *name, unsigned int type, unsigned int value8, unsigned int valueC,
                   unsigned int magic, unsigned int unshared, const char *parentName,
                   unsigned int flags) {
    func_0017C790(name, type, SERVER_RECORD_FLAG, flags);
    AppendInt(0);
    AppendInt(value8);
    AppendInt(valueC);
    AppendInt(magic);
    AppendInt(unshared);
    func_0017C688(parentName);
}

void func_0017CF28(WadEntry **entry, const void **payload) {
    // The original overwrites the start of the name and leaves the size at zero.
    // For the engine servers the count is 0x30, so the manager copies "0" as the name.
    D_00304718 = WAD_NAME_OFFSET;
    AppendInt(D_00304710);
    *entry = (WadEntry *)D_00304714;
    *payload = D_00304714 + sizeof(WadEntry);
}

void func_0017CF78(const char *name, unsigned int type) {
    char text[NAME_BUFFER_SIZE];
    strcpy(text, name);
    strcat(text, "_engine");
    func_0017CE00(text, type, 1024, 1024, 0, 0, D_002B1300, 0);
    WadEntry *entry;
    const void *payload;
    func_0017CF28(&entry, &payload);
    const ItemHeader *data = static_cast<const ItemHeader *>(payload);
    ItemHeader *header = ServerOf(data->tag & 0xFFFF)->Slot10(entry, data);
    ServerItem *item = ServerOf(header->tag & 0xFFFF)->Slot5(header);
    ServerOf(item->type)->Slot6(item);
    ServerOf(item->type)->Slot16(item);
}

void func_0017D0A0(void) {
    char buffer[ENTRY_BUFFER_SIZE];
    D_00304718 = 0;
    D_00304714 = buffer;
    func_0017CBD0("Master_Server", 0, MASTER_SERVER_TYPE, 100, 100, 0x7FFF);
    func_0017CCB8("WadServer", MASTER_SERVER_TYPE, WAD_SERVER_TYPE, 128, 128, 0x7F0F, 0, 0);
    func_0017CBD0("ProServer", MASTER_SERVER_TYPE, PRO_SERVER_TYPE, 0, 0, 0x7FFF);
    func_0017CCB8("GOServer", MASTER_SERVER_TYPE, CONTEXT_SERVER_TYPE, 512, 512, 0x5F00, 128, 128);
    func_0017CCB8("AnimServer", MASTER_SERVER_TYPE, ANIM_SERVER_TYPE, 128, 128, 0x7100, 256, 256);
    func_0017CCB8("BhvrServer", MASTER_SERVER_TYPE, BEHAVIOR_SERVER_TYPE, 128, 128, 0x7002, 130,
                  130);
    func_0017CBD0("EvtServer", MASTER_SERVER_TYPE, EVENT_SERVER_TYPE, 0, 0, 0x7001);
    func_0017CCB8("CollisionServer", MASTER_SERVER_TYPE, COLLISION_SERVER_TYPE, 128, 128, 0x6200,
                  200, 200);
    func_0017CCB8("ScriptServer", MASTER_SERVER_TYPE, SCRIPT_SERVER_TYPE, 128, 128, 0x6000, 1024,
                  1024);
    func_0017CCB8("CameraServer", MASTER_SERVER_TYPE, CAMERA_SERVER_TYPE, 128, 128, 0x5E00, 64, 64);
    func_0017CCB8("WaypointServer", MASTER_SERVER_TYPE, WAYPOINT_SERVER_TYPE, 128, 128, 0x5E00,
                  64, 64);
    func_0017CCB8("EffectsServer", MASTER_SERVER_TYPE, EFFECTS_SERVER_TYPE, 128, 128, 0x5E00, 512,
                  512);
    func_0017CCB8("LightServer", MASTER_SERVER_TYPE, LIGHT_SERVER_TYPE, 100, 100, 0x5D00, 128, 128);
    func_0017CCB8("MatServer", MASTER_SERVER_TYPE, MATERIAL_SERVER_TYPE, 512, 512, 0x5C00, 512,
                  512);
    func_0017CCB8("TextureServer", MASTER_SERVER_TYPE, TEXTURE_SERVER_TYPE, 128, 128, 0x5B00, 512,
                  512);
    func_0017CCB8("GfxClutServer", MASTER_SERVER_TYPE, CLUT_SERVER_TYPE, 128, 128, 0x5A00, 512,
                  512);
    func_0017CCB8("EmitterServer", MASTER_SERVER_TYPE, EMITTER_SERVER_TYPE, 128, 128, 0x5902,
                  1000, 1000);
    func_0017CCB8("SoundServer", MASTER_SERVER_TYPE, SOUND_SERVER_TYPE, 128, 128, 0x5901, 1000,
                  1000);
    func_0017CCB8("renMasterSvr", MASTER_SERVER_TYPE, RENDER_MASTER_SERVER_TYPE, 100, 100, 0x5900,
                  0x8000, 0x4B000);
    func_0017CCB8("renModelServer", RENDER_MASTER_SERVER_TYPE, MODEL_SERVER_TYPE, 128, 128,
                  0x1000, 500, 500);
    func_0017CCB8("renParticleSvr", RENDER_MASTER_SERVER_TYPE, PARTICLE_SERVER_TYPE, 128, 128,
                  0x1000, 1000, 1000);
    func_0017CCB8("renFlashServer", RENDER_MASTER_SERVER_TYPE, FLASH_SERVER_TYPE, 128, 128,
                  0x1000, 500, 500);
    func_0017CCB8("renLineServer", RENDER_MASTER_SERVER_TYPE, LINE_SERVER_TYPE, 128, 128, 0x1000,
                  500, 500);
    func_0017CCB8("renShadowServer", RENDER_MASTER_SERVER_TYPE, SHADOW_SERVER_TYPE, 128, 128,
                  0x1000, 64, 64);
    func_0017CCB8("renEEPrimSvr", RENDER_MASTER_SERVER_TYPE, PRIM_SERVER_TYPE, 128, 128, 0x1000,
                  500, 500);
    func_0017CBD0("renPrimMaster", MASTER_SERVER_TYPE, PRIM_MASTER_SERVER_TYPE, 128, 128, 0x5700);
    func_0017CBD0("renSTriStripSvr", PRIM_MASTER_SERVER_TYPE, SKINNED_STRIP_SERVER_TYPE, 128, 128,
                  0x3000);
    func_0017CBD0("renTriStripSvr", PRIM_MASTER_SERVER_TYPE, TRI_STRIP_SERVER_TYPE, 128, 128,
                  0x2000);
    func_0017CBD0("renPtclPrimSvr", PRIM_MASTER_SERVER_TYPE, PARTICLE_PRIM_SERVER_TYPE, 128, 128,
                  0x1000);
    func_0017CBD0("renLStripSvr", PRIM_MASTER_SERVER_TYPE, LINE_STRIP_SERVER_TYPE, 128, 128, 0x800);
    func_0017CBD0("renFlashPrimSvr", PRIM_MASTER_SERVER_TYPE, FLASH_PRIM_SERVER_TYPE, 128, 128,
                  0x500);
    func_0017CBD0("EpiServer", MASTER_SERVER_TYPE, EPI_SERVER_TYPE, 0, 0, 0);
    func_0017CF78("GFXX", CLUT_SERVER_TYPE);
    func_0017CF78("TXRX", TEXTURE_SERVER_TYPE);
    func_0017CF78("MATX", MATERIAL_SERVER_TYPE);
    func_0017CF78("SNDX", SOUND_SERVER_TYPE);
    func_0017CF78("LGTX", LIGHT_SERVER_TYPE);
    func_0017CF78("FLPX", FLASH_SERVER_TYPE);
    func_0017CF78("LINE", LINE_SERVER_TYPE);

    StartGroup();
    func_0017C860("stencil", 0.4f, 0.4f, 0.4f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 1);
    func_0017CA38(D_002B1300, 0x10000000, 0x44000000, 0xEFFFFFFF, 0x00FEFF7B, 0,
                  2.0f, 2.0f, 2.0f, 1.0f, 1.0f);
    func_0017C808();
    func_0017C768("MAT_stencil", GROUP_END_ENTRY_TYPE, 0);

    StartGroup();
    func_0017C860("trail1", 1.0f, 1.0f, 1.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 1);
    func_0017CA38(D_002B1300, 0, 0x48090000, 0xFFFFFFFF, 0x00F6FF7B, 0,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    func_0017C808();
    func_0017C768("MAT_trail1", GROUP_END_ENTRY_TYPE, 0);
}
