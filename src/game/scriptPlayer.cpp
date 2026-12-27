#include "game/assert.h"
#include "game/libc.h"
#include "game/scriptPlayer.h"

// Add a handler at the head of the list or, without one, remove the first with this name.
// Nothing looks for a duplicate and nothing is freed. The padded label of the block that
// unlinks a handler suggests an assert at the start.
extern "C" void func_00144680(ScriptPlayer *player, const char *name, Class_002C2E30 *handler) {
    GAME_ASSERT();
    if (handler) {
        handler->name = name;
        handler->nameLength = func_00289A28(name);
        handler->next = player->handlers;
        player->handlers = handler;
        handler->commandCount = 0;
    } else {
        Class_002C2E30 *previous = 0;
        for (Class_002C2E30 *node = player->handlers; node; node = node->next) {
            if (strcmp(node->name, name) == 0) {
                if (previous) {
                    previous->next = node->next;
                } else {
                    player->handlers = node->next;
                }
                return;
            }
            previous = node;
        }
    }
}

// Find the first handler whose name the text starts with.
extern "C" Class_002C2E30 *func_00144730(ScriptPlayer *player, const char *text) {
    for (Class_002C2E30 *handler = player->handlers; handler; handler = handler->next) {
        if (strncmp(handler->name, text, handler->nameLength) == 0) {
            return handler;
        }
    }
    return 0;
}

// Call slot 5 of every handler.
extern "C" void func_00144790(ScriptPlayer *player) {
    for (Class_002C2E30 *handler = player->handlers; handler; handler = handler->next) {
        handler->Slot5();
    }
}

// Find a clip by name among the direct children.
extern "C" Class_002BF4C0 *func_001447E0(const char *name, Class_002BF4C0 *object) {
    for (int i = 0; i < object->data->childCount; i++) {
        Class_002BF4E0 *child = object->children[i].object;
        if (child && child->Slot2()) {
            Class_002BF4C0 *clip = static_cast<Class_002BF4C0 *>(child);
            if (clip->name && strcmp(clip->name, name) == 0) {
                return clip;
            }
        }
    }
    return 0;
}

const int LEVEL_NAME_LENGTH = 6;

// Follow a path such as "/menu/../button" from a clip. A path that starts with "/" or with
// a level starts at the root, whatever the level's number. An empty path is the clip
// itself. Returns null when a part is not found.
extern "C" Class_002BF4C0 *func_001448A0(const char *path, Class_002BF4C0 *object) {
    ScriptPlayer *player = object->player;
    if (!path || !*path) {
        return object;
    }
    if (*path == '/') {
        object = player->root;
    } else if (func_0028D2F0(path, "_level", LEVEL_NAME_LENGTH) == 0) {
        path += LEVEL_NAME_LENGTH;
        while (*path && *path != '/') {
            path++;
        }
        object = player->root;
    }
    if (!object) {
        return 0;
    }
    char buffer[256];
    func_00289D38(buffer, path, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = 0;
    char *part = strtok(buffer, "/");
    while (part) {
        if (strcmp(part, "..") == 0) {
            object = func_00149B10(object->parent);
        } else if (strcmp(part, ".") != 0) {
            object = func_001447E0(part, object);
        }
        if (!object) {
            break;
        }
        part = strtok(0, "/");
    }
    return object;
}

// Follow a path given by its start and length. Nothing checks that it fits the buffer.
extern "C" Class_002BF4C0 *func_001449D0(const char *text, int length, Class_002BF4C0 *object) {
    char buffer[64];
    func_00289D38(buffer, text, length);
    buffer[length] = 0;
    return func_001448A0(buffer, object);
}

// The number of the frame with a label, or -1.
extern "C" int func_00144D20(const char *label, Class_002BF4C0 *object) {
    ScriptClipData *data = object->data;
    for (unsigned int i = 0; i < data->frameCount; i++) {
        unsigned short offset = data->frames[i].label;
        const char *text = offset == SCRIPT_NO_LABEL ? 0 : object->player->movie->strings + offset;
        if (text && strcmp(label, text) == 0) {
            return data->frames[i].frame;
        }
    }
    return -1;
}

// The index of a frame given by its label or by its number, which starts at 1. Anything
// else gives the first frame.
extern "C" int func_00144DE8(const char *text, Class_002BF4C0 *object) {
    int frame = func_00144D20(text, object);
    if (frame >= 0) {
        return frame;
    }
    frame = (int)func_00143B38(text) - 1;
    return frame >= 0 ? frame : 0;
}

const int COMMAND_PREFIX_LENGTH = 10;

// Give a command to its handler and leave the name of the variable with its result in
// D_00304948. Other addresses do nothing. The padded label at the end suggests an assert
// after the call.
extern "C" void func_00144E40(Class_002BF4C0 *object, const char *url, const char *target) {
    if (strncmp(url, "FSCommand:", COMMAND_PREFIX_LENGTH) == 0) {
        const char *text = url + COMMAND_PREFIX_LENGTH;
        Class_002C2E30 *handler = func_00144730(object->player, text);
        if (handler) {
            handler->commandCount++;
            object->player->current = object;
            handler->Slot3(text + handler->nameLength, target, handler->commandCount);
            object->player->current = 0;
            GAME_ASSERT();
            func_0028A2B0(D_00304948, "FS_Result__%s_%d", handler->name, handler->commandCount);
        }
    }
}
