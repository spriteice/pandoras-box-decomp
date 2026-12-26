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
    void *space = D_0033105C + D_00331060;
    D_00331060 += size;
    return space;
}

// Take space for data that VIF1 reads from the end of the shared context.
inline void *TakeContextSpace(Class_002BFD30 *context, unsigned int size) {
    context->end -= size / sizeof(*context->end);
    return context->end;
}

inline void LinkPart(RenderList *list, int pass, unsigned int layer, unsigned int bucket,
                     DrawPacket *packet, DrawNode *node, DrawPart *part, int clip) {
    DrawItem *item = static_cast<DrawItem *>(TakeRenderSpace(sizeof(DrawItem)));
    DrawItem **head = &list->layers[pass][layer].buckets[bucket & 0x7FFF];
    DrawItem *old = *head;
    if (!old && part->unk38) {
        func_00166BE8(part->unk38);
        GAME_ASSERT();
    }
    *head = item;
    item->next = old;
    item->part = part;
    item->unk10 = 1.0f;
    item->clip = clip;
    item->packet = packet;
    item->unk14 = 0;
    item->node = node;
    item->unk15 = 0;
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
        int buffer = instance->written;
        PrimPacket *packet = instance->packets[buffer];
        instance->drawn = buffer;
        if (!packet || !(mask & instance->drawMask)) {
            continue;
        }
        const Matrix &inverse = camera->View();
        const Matrix &world = instance->World();
        Matrix product = Multiply(inverse, world);
        int clip = 1;
        if (instance->Header()->flags & 0x10) {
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
        node->unk0 = D_00331068;
        node->instance = instance;
        node->matrices = matrices;
        matrices->unk40 = product;
        matrices->unk0 = matrices->unk40;
        unsigned long set = instance->set;
        if (set & 0x800) {
            Vector position;
            position.q = WithUnitW(world.w.q);
            node->unk4 = func_00152110(D_0029C084, 0, position, (int)(set & 8));
        } else {
            GAME_ASSERT();
            node->unk4 = 0;
        }
        DrawModel *model = instance->draw->models[packet->unk8];
        ModelExtra *extra = model->unk44;
        if (extra && extra->flags & 0x10) {
            RenderServer3 *server = static_cast<RenderServer3 *>(D_0032E848[3]);
            server->extras[server->extraCount++] = extra;
        }
        unsigned int key = model->sortKey;
        int opaque = 0;
        if (GetW(instance->unkB0.q) == 1.0f) {
            opaque = !(instance->set & 0x80000);
        }
        if (!opaque) {
            key |= 0x8000;
        }
        RenderList *list = instance->set & 0x1800 ? D_0029C2BC : D_0029C2B8;
        unsigned int layer = 0;
        if (key & 0x8000) {
            layer = model->layer;
        }
        int index = instance->unk145;
        if (index == -1) {
            list->counts[pass][layer] += model->partCount;
            layer = layer < 2 ? layer : 1;
            for (int i = model->partCount - 1; i >= 0; i--) {
                LinkPart(list, pass, layer, key + i, packet, node, model->parts[i], clip);
            }
        } else {
            list->counts[pass][layer]++;
            layer = layer < 2 ? layer : 1;
            LinkPart(list, pass, layer, key + index, packet, node, model->parts[index], clip);
        }
    }
}
