#include "game/assert.h"
#include "game/libc.h"
#include "game/scriptPlayer.h"

// Prepend without checking for duplicates, or unlink the first name match without freeing it.
// The padded label for unlinking through the previous handler suggests an earlier assert.
extern "C" void func_00144680(ScriptPlayer *player, const char *name, Class_002C2E30 *handler) {
    GAME_ASSERT();
    if (handler) {
        handler->name = name;
        handler->nameLength = strlen(name);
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

// Update each handler in list order.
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

// Follow a path from this clip, or from the root for "/" and "_level" prefixes.
// A null or empty path keeps the clip. A missing part, or ".." above the root, gives null.
// Only the first 255 characters count.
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

// Read a variable, optionally qualified by a path before a colon. The first handler whose
// name starts the variable's gets it, otherwise the clip's table. Zero means found.
// Exactly FS_Result gives the name of the last result's variable. FS_Result, two characters,
// a handler's name, one character and a number give that command's result. It may be null and
// still returns zero. Nothing checks the separators or the number. Without a handler such a
// name is looked up like any other.
extern "C" int func_00144A20(Class_002BF4C0 *object, const char *name, int *type, char **value) {
    static int length = strlen("FS_Result");
    if (*name == 'F' && strncmp(name, "FS_Result", length) == 0) {
        int size = strlen(name);
        if (size == length) {
            *type = SCRIPT_STRING;
            *value = D_00304948;
            return 0;
        }
        if (size > length + 2) {
            const char *text = name + length + 2;
            Class_002C2E30 *handler = func_00144730(object->player, text);
            if (handler) {
                int number = atoi(text + handler->nameLength + 1);
                // Only the instruction order suggests asserts around Slot4.
                GAME_ASSERT();
                char *result = handler->Slot4(number);
                GAME_ASSERT();
                *type = SCRIPT_STRING;
                *value = result;
                return 0;
            }
        }
    }
    const char *colon = func_00289624(name, ':');
    if (colon) {
        object = func_001449D0(name, colon - name, object);
        if (!object) {
            return 1;
        }
        name = colon + 1;
    }
    Class_002C2E30 *handler = func_00144730(object->player, name);
    if (!handler) {
        return object->variables.func_00144088((const unsigned char *)name, type, value);
    }
    object->player->current = object;
    int result = handler->Slot1(name + handler->nameLength, type, value);
    object->player->current = 0;
    return result;
}

// Set a variable through the first handler whose name starts the variable's, or in the clip's
// table. Zero means stored. Names that start with FS_Result are rejected before looking for a path.
extern "C" int func_00144BE8(Class_002BF4C0 *object, const char *name, int type, const void *data) {
    static int length = strlen("FS_Result");
    if (*name == 'F' && strncmp(name, "FS_Result", length) == 0) {
        // The padded label at the path lookup suggests an assert.
        GAME_ASSERT();
        return 1;
    }
    const char *colon = func_00289624(name, ':');
    if (colon) {
        object = func_001449D0(name, colon - name, object);
        if (!object) {
            return 1;
        }
        name = colon + 1;
    }
    Class_002C2E30 *handler = func_00144730(object->player, name);
    if (handler) {
        object->player->current = object;
        int result = handler->Slot2(name + handler->nameLength, type, data);
        object->player->current = 0;
        return result;
    }
    return object->variables.func_00144138((const unsigned char *)name, type, data);
}

// Return the first frame with this label, or -1.
extern "C" int func_00144D20(const char *label, Class_002BF4C0 *object) {
    ScriptClipData *data = object->data;
    for (unsigned int i = 0; i < data->recordCount; i++) {
        unsigned short offset = data->frames[i].label;
        const char *text = offset == SCRIPT_NO_LABEL ? 0 : object->player->movie->strings + offset;
        if (text && strcmp(label, text) == 0) {
            return data->frames[i].frame;
        }
    }
    return -1;
}

// Try a label first. Otherwise read a one-based number without checking the digits
// and clamp the resulting index to at least zero.
extern "C" int func_00144DE8(const char *text, Class_002BF4C0 *object) {
    int frame = func_00144D20(text, object);
    if (frame >= 0) {
        return frame;
    }
    frame = (int)func_00143B38(text) - 1;
    return frame >= 0 ? frame : 0;
}

const int COMMAND_PREFIX_LENGTH = 10;

// Dispatch an FSCommand and write its result variable's name to D_00304948, whose size is
// not checked. Other addresses, and commands without a handler, do nothing.
// The padded exit and the order of the clear and format arguments suggest an assert.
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
