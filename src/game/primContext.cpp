#include "game/primContext.h"

// Assign the next context list to these servers.
Class_002BD1D8::Class_002BD1D8(const ServerGroupRecord *record) : Class_002C2E68(record) {
    func_00135FC0(PRIM_SERVER_TYPE);
}

// Stop each instance that has one of the two low flags, unless it is suspended.
void renEEPrimContext::Slot27() {
    ManagerIterator it(first);
    while (!it.Done()) {
        ServerItem *item = static_cast<ServerItem *>(it.current);
        it.Advance();
        if (!(item->flags & SERVER_ITEM_SKIP_UPDATE) && (item->flags & 3)) {
            Slot8(item);
        }
    }
}

// Take space for one object from the arena of the render lists.
inline void *TakeRenderSpace(unsigned int size) {
    unsigned int offset = D_00331060;
    D_00331060 += size;
    return D_0033105C + offset;
}

// Take space for data that VIF1 reads from the end of the shared context.
inline void *TakeContextSpace(Class_002BFD30 *context, unsigned int size) {
    context->end -= size / sizeof(*context->end);
    return context->end;
}

// Put one part of a model at the head of its bucket. If the bucket was empty and the
// part has an object at unk38, probably a texture, that goes to func_00166BE8 first.
inline void LinkPart(RenderList *list, int pass, unsigned int layer, unsigned int key, int index,
                     DrawPacket *packet, DrawNode *node, const DrawModel *model, int clip) {
    DrawPart *part = model->Part(index);
    // The label before the bucket store is padded in the copy for a single part.
    GAME_ASSERT();
    DrawItem *item = static_cast<DrawItem *>(TakeRenderSpace(sizeof(DrawItem)));
    DrawItem **head = &list->layers[pass][layer].buckets[(key + index) & DRAW_BUCKET_MASK];
    DrawItem *old = *head;
    if (!old && part->unk38) {
        func_00166BE8(part->unk38);
    }
    *head = item;
    item->next = old;
    item->packet = packet;
    item->node = node;
    item->part = part;
    item->unk10 = 1.0f;
    item->unk14 = 0;
    item->unk15 = 0;
    item->clip = clip;
}

// The lights near the instance's position. The padded else label in Slot3 shows the
// assert, and so does the order. The position is loaded before the light object.
inline LightBlock *LightsNear(const Matrix &world, int flag) {
    Vector position;
    position.q = WithUnitW(world.w.q);
    GAME_ASSERT();
    return func_00152110(D_0029C084, 0, position, flag);
}

// Link the packets of the visible instances into the render lists.
void renEEPrimContext::Slot3() {
    DrawView *view = D_0033104C;
    Camera *camera = view->FirstCamera();
    if (!camera) {
        return;
    }
    unsigned int mask = view->drawMask;
    if (!(mask & drawMask)) {
        return;
    }
    int pass = D_00331058;
    for (ManagerIterator it(first); !it.Done(); it.Advance()) {
        PrimInstance *instance = static_cast<PrimInstance *>(static_cast<ServerItem *>(it.current));
        PrimPacket *packet = instance->packets[instance->written];
        instance->drawn = instance->written;
        if (!packet || !(mask & instance->drawMask)) {
            continue;
        }
        const Matrix &inverse = camera->View();
        const Matrix &world = instance->World();
        Matrix product = Multiply(inverse, world);
        int clip = 1;
        if (instance->Header()->flags & PRIM_CULL_SPHERE) {
            Quadword sphere = instance->unkE0.q;
            Quadword center = CopyW(Transform(product, WithUnitW(sphere)), sphere);
            int result = func_00169120(view, GetX(center), GetY(center), GetZ(center),
                                       GetW(center));
            // The original gives up on all the instances after this one too.
            if (result == (int)0x80000000) {
                return;
            }
            if (!result) {
                clip = 0;
            }
        }
        DrawNode *node = static_cast<DrawNode *>(TakeRenderSpace(sizeof(DrawNode)));
        RenderMatrices *matrices = static_cast<RenderMatrices *>(
            TakeContextSpace(D_00331048, sizeof(RenderMatrices)));
        node->views = D_00331068;
        node->instance = instance;
        node->SetMatrices(matrices, product);

        unsigned long set = instance->set;
        LightBlock *lights;
        if (set & 0x800) {
            lights = LightsNear(world, (int)(set & 8));
        } else {
            lights = 0;
        }
        node->lights = lights;

        DrawModel *model = instance->Model(packet);
        ModelExtra *extra = model->unk44;
        if (extra && (extra->flags & 4)) {
            RenderServer3 *server = static_cast<RenderServer3 *>(ServerOf(3));
            server->extras[server->extraCount++] = extra;
        }

        // A guess from the test of w. The 0x80000 flag also selects the model layer.
        unsigned int key = model->sortKey;
        int opaque = 0;
        if (GetW(instance->unkB0.q) == 1.0f && !(instance->set & 0x80000)) {
            opaque = 1;
        }
        if (!opaque) {
            key |= DRAW_KEY_USE_LAYER;
        }
        // Either bit selects the second list. Only 0x800 requests lights here.
        RenderList *list = instance->set & 0x1800 ? D_0029C2BC : D_0029C2B8;
        unsigned int layer = (key & DRAW_KEY_USE_LAYER) ? model->layer : 0;
        int index = instance->unk145;
        if (index == -1) {
            list->CountParts(pass, layer, model->partCount);
            for (int i = model->partCount - 1; i >= 0; i--) {
                LinkPart(list, pass, layer, key, i, packet, node, model, clip);
            }
        } else {
            list->CountPart(pass, layer);
            LinkPart(list, pass, layer, key, index, packet, node, model, clip);
        }
    }
}
