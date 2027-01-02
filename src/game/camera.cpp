#include "game/camera.h"
#include "game/Class_002BBB08.h"
#include "game/libc.h"
#include "game/math.h"
#include "game/stdDynaStringDB.h"
#include "game/wadContext.h"

const char D_002B1300[] = "";
const char D_002B16B0[] = "RCM_%s";
const char D_002B16B8[] = "RCM_";

// Make a header without a file: the prefix and the given name, the default field of view and
// no elements.
CameraHeader::CameraHeader(const char *base) : InstanceHeader(CAMERA_SERVER_TYPE, 0) {
    unk74 = 0;
    func_0028A2B0(name, D_002B16B0, base);
    func_0028943C(&params, 0, sizeof(params));
    elements = 0;
    params.settings.fov = 0.95002f;
    count = 0;
}

// Copy the settings and lower four of them to their limits. The header takes the name of the
// wad entry with the prefix over its first four characters. Copy the elements through the last
// nonempty name. Empty names inside that range stay in it.
CameraHeader::CameraHeader(const WadEntry *entry, const CameraRecord *record)
    : InstanceHeader(record, 0) {
    params = record->params;
    // Only the order shows the assert. The first clamp loads unk2C before unk28.
    GAME_ASSERT();
    if (params.settings.unk2C > params.settings.unk28) {
        params.settings.unk2C = params.settings.unk28;
    }
    if (params.settings.unk30 > params.settings.unk34) {
        params.settings.unk30 = params.settings.unk34;
    }
    if (params.settings.unk14 > params.settings.unk10) {
        params.settings.unk14 = params.settings.unk10;
    }
    if (params.settings.unk1C > params.settings.unk18) {
        params.settings.unk1C = params.settings.unk18;
    }
    unk74 = func_0013E318(record->name);
    strcpy(name, entry->name);
    // A pointer gives the unaligned four-byte copy, as for sound emitters.
    const char *prefix = D_002B16B8;
    memcpy(name, prefix, sizeof(D_002B16B8) - 1);
    strcpy(recordName, record->name);
    elements = 0;
    for (count = CAMERA_ELEMENT_COUNT; count; count--) {
        if (strcmp(D_002B1300, record->elements[count - 1].name.Text())) {
            break;
        }
    }
    if (count) {
        elements = new CameraElement[count];
        for (int i = 0; i < count; i++) {
            elements[i] = record->elements[i];
        }
    }
}

// Take the memory from the current camera server's pool.
void *Camera::operator new(unsigned int) {
    return func_0013DA10(
        static_cast<Class_002BBB08 *>(ServerOf(CAMERA_SERVER_TYPE)->Slot18())->pool);
}

// Register the camera if the name is free, then initialise its matrix and other fields.
Camera::Camera(CameraHeader *h) : PlacedInstance(h) {
    // Only the order shows this assert. The field of view is read before the
    // compiler reuses the header register for both stores of 1 to unk100.
    GAME_ASSERT();
    fov = h->params.settings.fov;
    unk100 = 1;
    if (!func_0017A658(Header()->name)) {
        func_00175958()->func_00175B38(Header()->name, this);
    }
    unkFC = 0.95002f;
    SetIdentity(matrixB0);
    unk100 = 1;
    unk10C = -100.0f;
    unk110 = -200.0f;
    unk114 = 64;
    unkF0 = 0;
    unk104 = 0;
    unk108 = 0;
    unk118 = 0;
}

// Remove the name only if it still stands for this camera.
Camera::~Camera() {
    if (header && func_0017A658(Header()->name) == this) {
        func_00175958()->func_00175C08(Header()->name);
    }
}

// The item that holds the nodes of the owner's attachment.
ServerItem3 *Camera::func_0013EBA8() {
    if (owner && owner->attached) {
        return owner->attached->nodes;
    }
    return 0;
}

// Bind the field of view to the node. Leave unk104 alone if neither test succeeds.
void Camera::Bind() {
    AttachmentNode *node = func_00130240();
    if (node) {
        *node->unk60 = &fov;
        *node->unk64 = 1;
    }
    if ((func_0013EBA8() && number >= 0) || node) {
        unk104 = 1;
    }
}

// Divide the tangent of half the field of view by unkFC.
float Camera::func_0013EC48() {
    float cosine;
    float sine = func_00183B88(fov * 0.5f, &cosine);
    return sine / cosine / unkFC;
}

// Use the camera pool of the last wad in the chain. If it has none, make one in the current wad.
Class_002BBB08::Class_002BBB08(const ServerRecord *record) : Class_002BFC10(record) {
    wadContext *current = CurrentWad();
    ServerNodeHead *list = current->PoolList(CAMERA_SERVER_TYPE);
    if (!list) {
        pool = func_00187868(current, CAMERA_SERVER_TYPE, sizeof(Camera), 0, 4, sizeof(Vector));
    } else {
        pool = static_cast<WadPoolNode *>(list->next)->pool;
    }
}

// The base handles teardown. The pool belongs to the wad.
Class_002BBB08::~Class_002BBB08() {}

// Make the header on the current heap. The record starts with the same tag as an ItemHeader.
ItemHeader *Class_002BBB08::Slot10(WadEntry *entry, const ItemHeader *data) {
    return new CameraHeader(entry, reinterpret_cast<const CameraRecord *>(data));
}

// Make the camera in the wad's pool.
ServerItem *Class_002BBB08::Slot19(ItemHeader *header) {
    return new (pool) Camera(static_cast<CameraHeader *>(header));
}

// Destroy the camera in place before returning its storage.
void Class_002BBB08::Slot21(Class_002C0978 *item) {
    static_cast<Camera *>(static_cast<ServerItem *>(item))->~Camera();
    func_0013DB18(pool, item);
}

// Request a stop for each server that has one of the two low flags, unless it is suspended.
// Slot 8 stops it with the last start gone. No server gets an update of its own here.
void Class_002BBA28::Slot3() {
    ManagerIterator it(first);
    while (!it.Done()) {
        Class_002C0978 *server = it.Get();
        it.Advance();
        // The padded end of the loop body shows the assert after advancing.
        GAME_ASSERT();
        if (!(server->flags & SERVER_ITEM_SKIP_UPDATE) && (server->flags & 3)) {
            Slot8(server);
        }
    }
}
