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

// Read a property as a type and a pointer to its value. Most values go into statics, so the
// next call can overwrite them. An unknown number leaves both outputs alone.
// The padded exit label suggests an assert in the default case.
extern "C" void func_00144F18(Class_002BF4C0 *clip, int property, int *type, const void **value) {
    static unsigned char boolean = 0;
    static int integer = 0;
    static float number = 0.0f;
    static char text[256];
    switch (property) {
    case PROPERTY_X:
        *type = SCRIPT_FLOAT;
        number = clip->x;
        *value = &number;
        break;
    case PROPERTY_Y:
        *type = SCRIPT_FLOAT;
        number = clip->y;
        *value = &number;
        break;
    case PROPERTY_X_SCALE:
        *type = SCRIPT_FLOAT;
        number = clip->xScale;
        *value = &number;
        break;
    case PROPERTY_Y_SCALE:
        *type = SCRIPT_FLOAT;
        number = clip->yScale;
        *value = &number;
        break;
    case PROPERTY_CURRENT_FRAME:
        *type = SCRIPT_INTEGER;
        integer = clip->frame + 1;
        *value = &integer;
        break;
    case PROPERTY_TOTAL_FRAMES:
        // The stack copies a word, including the child count in the upper half.
        *type = SCRIPT_INTEGER;
        *value = &clip->data->frameCount;
        break;
    case PROPERTY_ALPHA:
        *type = SCRIPT_FLOAT;
        number = clip->alpha;
        *value = &number;
        break;
    case PROPERTY_VISIBLE:
        *type = SCRIPT_BOOLEAN;
        boolean = clip->visible;
        *value = &boolean;
        break;
    case PROPERTY_WIDTH:
        *type = SCRIPT_FLOAT;
        number = clip->width;
        *value = &number;
        break;
    case PROPERTY_HEIGHT:
        *type = SCRIPT_FLOAT;
        number = clip->height;
        *value = &number;
        break;
    case PROPERTY_ROTATION:
        *type = SCRIPT_FLOAT;
        number = clip->rotation;
        *value = &number;
        break;
    case PROPERTY_TARGET:
        // Each strcpy ends the string at the moved slash, so only the outermost parent remains.
        // A null root name goes to strlen for a descendant and to strcat for the root itself.
        // Nothing checks that the path fits.
        *type = SCRIPT_STRING;
        text[0] = 0;
        for (Class_002BF4E0 *object = clip->parent; object; object = object->parent) {
            if (object->Slot2()) {
                const char *name = static_cast<Class_002BF4C0 *>(object)->name;
                int length = strlen(name);
                if (strlen(text) != 0) {
                    memmove(text + 1 + length, text, strlen(text));
                }
                text[0] = '/';
                strcpy(text + 1, name);
            }
        }
        strcat(text, "/");
        strcat(text, clip->name);
        *value = text;
        break;
    case PROPERTY_FRAMES_LOADED:
        // Always true, even though Flash defines this as a frame count.
        *type = SCRIPT_BOOLEAN;
        boolean = 1;
        *value = &boolean;
        break;
    case PROPERTY_NAME:
        *type = SCRIPT_STRING;
        *value = clip->name;
        break;
    case PROPERTY_DROP_TARGET:
        *type = SCRIPT_STRING;
        text[0] = 0;
        *value = text;
        break;
    case PROPERTY_URL:
        *type = SCRIPT_STRING;
        strcpy(text, "Flash Movie");
        *value = text;
        break;
    case PROPERTY_HIGH_QUALITY:
        *type = SCRIPT_INTEGER;
        *value = &clip->player->quality;
        break;
    case PROPERTY_FOCUS_RECT:
        *type = SCRIPT_BOOLEAN;
        boolean = 0;
        *value = &boolean;
        break;
    case PROPERTY_SOUND_BUFFER_TIME:
        *type = SCRIPT_INTEGER;
        integer = 0;
        *value = &integer;
        break;
    default:
        GAME_ASSERT();
    }
}

// Set a property from a value of any type. The read-only and the unknown ones are ignored.
// The interpreter always passes a string.
extern "C" void func_001451E0(Class_002BF4C0 *clip, int property, int type, const void *data) {
    switch (property) {
    case PROPERTY_X:
        clip->x = func_00143E00(type, data);
        break;
    case PROPERTY_Y:
        clip->y = func_00143E00(type, data);
        break;
    case PROPERTY_X_SCALE:
        clip->xScale = func_00143E00(type, data);
        break;
    case PROPERTY_Y_SCALE:
        clip->yScale = func_00143E00(type, data);
        break;
    case PROPERTY_ALPHA:
        clip->alpha = func_00143E00(type, data);
        break;
    case PROPERTY_VISIBLE:
        clip->visible = func_00143C98(type, data);
        break;
    case PROPERTY_WIDTH:
        clip->width = func_00143E00(type, data);
        break;
    case PROPERTY_HEIGHT:
        clip->height = func_00143E00(type, data);
        break;
    case PROPERTY_ROTATION:
        clip->rotation = func_00143E00(type, data);
        break;
    case PROPERTY_HIGH_QUALITY: {
        int quality = func_00143D70(type, data);
        if (quality < 0) {
            quality = 0;
        } else if (quality > SCRIPT_MAX_QUALITY) {
            quality = SCRIPT_MAX_QUALITY;
        }
        clip->player->quality = quality;
        break;
    }
    }
}

// Called with the text of a trace action. Empty in this build.
extern "C" void func_001452F0(const char *) {
}
