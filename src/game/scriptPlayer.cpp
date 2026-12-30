#include "game/assert.h"
#include "game/camera.h"
#include "game/Class_002BA1B0.h"
#include "game/libc.h"
#include "game/random.h"
#include "game/scriptPlayer.h"
#include "game/startup.h"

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

// An FSCommand URL names the command. The window string supplies its arguments.
// Write the result variable's name to D_00304948 without checking its size.
// Other URLs and commands without a handler do nothing.
// The padded exit and the order of the clear and format arguments suggest an assert.
extern "C" void func_00144E40(Class_002BF4C0 *object, const char *url, const char *window) {
    if (strncmp(url, "FSCommand:", COMMAND_PREFIX_LENGTH) == 0) {
        const char *text = url + COMMAND_PREFIX_LENGTH;
        Class_002C2E30 *handler = func_00144730(object->player, text);
        if (handler) {
            handler->commandCount++;
            object->player->current = object;
            handler->Slot3(text + handler->nameLength, window, handler->commandCount);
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

// Read four bytes even for a 16-bit operand. All five reads compute the next
// cursor position between the halves of the load. The compiler keeps them together
// for a packed word.
static inline int ReadUnalignedWord(const unsigned char *code) {
    int value;
    asm("lwl %0, 3+%1" : "=r"(value) : "m"(*code));
    asm("lwr %0, %1" : "=r"(value) : "m"(*code), "0"(value));
    return value;
}

// The debug print, empty in this build.
extern "C" inline void func_00241420(const char *, ...) {
}

// Mode 0x82 counts the 147.456 MHz bus clock divided by 256, or 576,000 ticks
// per second. Both timestamps use 586 ticks per unit, about 1.017 ms.
const unsigned int SCRIPT_TIMER_TICKS = 586;
const float EQUAL_TOLERANCE = 0.000001f;

// Run until a zero action. The object must be a clip or have one as an ancestor.
// Actions from 0x80 carry a 16-bit length. Jumps start at the end of the operands.
// Paths start at the original clip, except in variable names, where they start at the
// current target. So an empty path in ACTION_SET_TARGET or ACTION_SET_TARGET_2 gives
// the original clip back. Both can leave target null. Then playback changes, commands
// and new variable values are dropped, and every variable reads as an empty string,
// even one named with a path. Properties and a frame named with a path still work.
// Pushes and pops never check the stack bounds. For an unknown property,
// ACTION_GET_PROPERTY pushes a type and pointer that the getter never set.
extern "C" void func_001452F8(unsigned char *start, Class_002BF4E0 *object) {
    Class_002BF4C0 *clip = func_00149B10(object);
    Class_002BF4C0 *target = clip;
    ScriptPlayer *player = clip->player;
    func_00241420("** %5d %s:%d ** ** ** ** **", D_0032ED58, clip->name, clip->frame);
    unsigned char *code = start;
    unsigned char *next;
    for (; *code; code = next) {
        int action = *code++;
        int length = 0;
        if (action & ACTION_HAS_LENGTH) {
            length = (unsigned short)ReadUnalignedWord(code);
            code += 2;
        }
        next = code + length;
        switch (action) {
        case ACTION_NEXT_FRAME:
            if (target && target->frame + 1 < target->data->frameCount) {
                target->nextFrame = target->frame + 1;
                if (!target->playing) {
                    target->playbackFlags = PLAYBACK_JUMP | PLAYBACK_STOP;
                }
            }
            break;
        case ACTION_PREVIOUS_FRAME:
            if (target && target->frame) {
                target->nextFrame = target->frame - 1;
                if (!target->playing) {
                    target->playbackFlags = PLAYBACK_JUMP | PLAYBACK_STOP;
                }
            }
            break;
        case ACTION_PLAY:
            func_00241420("Play");
            if (target) {
                target->playbackFlags = (target->playbackFlags & PLAYBACK_JUMP) | PLAYBACK_PLAY;
            }
            break;
        case ACTION_STOP:
            func_00241420("Stop");
            if (target) {
                target->playbackFlags = (target->playbackFlags & PLAYBACK_JUMP) | PLAYBACK_STOP;
            }
            break;
        case ACTION_TOGGLE_QUALITY:
            if (player->quality) {
                player->quality = 0;
            } else {
                player->quality = SCRIPT_MAX_QUALITY;
            }
            break;
        case ACTION_ADD: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            player->stack.func_00144410(a + b);
            break;
        }
        case ACTION_SUBTRACT: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            player->stack.func_00144410(a - b);
            break;
        }
        case ACTION_MULTIPLY: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            player->stack.func_00144410(a * b);
            break;
        }
        case ACTION_DIVIDE: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            if (b == 0.0f) {
                player->stack.func_00144450("#ERROR#", sizeof("#ERROR#"));
            } else {
                player->stack.func_00144410(a / b);
            }
            break;
        }
        case ACTION_EQUALS: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            float difference = a - b;
            player->stack.func_001443C8(difference > -EQUAL_TOLERANCE && difference < EQUAL_TOLERANCE);
            break;
        }
        case ACTION_LESS: {
            float b = func_00144578(player);
            float a = func_00144578(player);
            player->stack.func_001443C8(a < b);
            break;
        }
        case ACTION_AND: {
            int b = func_00144520(player);
            int a = func_00144520(player);
            player->stack.func_001443C8(a && b);
            break;
        }
        case ACTION_OR: {
            int b = func_00144520(player);
            int a = func_00144520(player);
            player->stack.func_001443C8(a || b);
            break;
        }
        case ACTION_NOT: {
            int value = func_00144520(player);
            player->stack.func_001443C8(!value);
            break;
        }
        case ACTION_STRING_EQUALS: {
            char *b = func_00144628(player);
            char *a = func_00144628(player);
            player->stack.func_001443C8(strcmp(a, b) == 0);
            func_00143C78(a);
            func_00143C78(b);
            break;
        }
        case ACTION_STRING_LENGTH: {
            char *text = func_00144628(player);
            player->stack.func_00144410(strlen(text));
            func_00143C78(text);
            break;
        }
        case ACTION_STRING_EXTRACT: {
            float countValue = func_00144578(player);
            float firstValue = func_00144578(player);
            char *text = func_00144628(player);
            int count = (int)countValue;
            int first = (int)firstValue;
            int size = strlen(text);
            if (count == 0 || first > size) {
                // Passing the array by name lets the compiler substitute another empty string.
                player->stack.func_00144450(&D_002B1300[0], 1);
            } else {
                if (first <= 0) {
                    first = 1;
                }
                if (count < 0 || count > size - (first - 1)) {
                    count = size - (first - 1);
                }
                char *part = (char *)func_00143C58(count + 1);
                func_00289D38(part, text + (first - 1), count);
                part[count] = 0;
                player->stack.func_00144450(part, count + 1);
                func_00143C78(part);
            }
            func_00143C78(text);
            break;
        }
        case ACTION_POP:
            player->stack.Drop();
            break;
        case ACTION_TO_INTEGER: {
            int value = (int)func_00144578(player);
            player->stack.func_00144410(value);
            break;
        }
        case ACTION_GET_VARIABLE: {
            int nameType;
            const void *name;
            int type = SCRIPT_STRING;
            char *value = const_cast<char *>(D_002B1300);
            player->stack.Pop(&nameType, &name);
            if (target) {
                func_00144A20(target, (const char *)name, &type, &value);
            }
            player->stack.func_00144278(type, value);
            break;
        }
        case ACTION_SET_VARIABLE: {
            int type;
            const void *value;
            int nameType;
            const void *name;
            player->stack.Pop(&type, &value);
            player->stack.Pop(&nameType, &name);
            if (target) {
                func_00144BE8(target, (const char *)name, type, value);
            }
            break;
        }
        case ACTION_SET_TARGET_2: {
            int type;
            const void *path;
            player->stack.Pop(&type, &path);
            // Without the assert the compiler sets up the clip argument during the pop.
            GAME_ASSERT();
            target = func_001448A0((const char *)path, clip);
            break;
        }
        case ACTION_STRING_ADD: {
            char *b = func_00144628(player);
            char *a = func_00144628(player);
            int lengthA = strlen(a);
            int size = lengthA + strlen(b) + 1;
            char *text = (char *)func_00143C58(size);
            // Only the order of the first strcpy's arguments suggests an assert.
            GAME_ASSERT();
            strcpy(text, a);
            strcpy(text + lengthA, b);
            player->stack.func_00144450(text, size);
            func_00143C78(text);
            func_00143C78(a);
            func_00143C78(b);
            break;
        }
        case ACTION_GET_PROPERTY: {
            int property = func_001445D0(player);
            char *path = func_00144628(player);
            Class_002BF4C0 *found = func_001448A0(path, clip);
            if (found) {
                int type;
                const void *value;
                func_00144F18(found, property, &type, &value);
                player->stack.func_00144278(type, value);
            }
            func_00143C78(path);
            break;
        }
        case ACTION_SET_PROPERTY: {
            char *value = func_00144628(player);
            int property = func_001445D0(player);
            char *path = func_00144628(player);
            Class_002BF4C0 *found = func_001448A0(path, clip);
            if (found) {
                func_001451E0(found, property, SCRIPT_STRING, value);
            }
            func_00143C78(path);
            func_00143C78(value);
            break;
        }
        case ACTION_TRACE: {
            char *text = func_00144628(player);
            func_001452F0(text);
            func_00143C78(text);
            break;
        }
        case ACTION_STRING_LESS: {
            char *b = func_00144628(player);
            char *a = func_00144628(player);
            player->stack.func_001443C8(strcmp(a, b) < 0);
            func_00143C78(a);
            func_00143C78(b);
            break;
        }
        case ACTION_RANDOM_NUMBER: {
            int count = (int)func_00144578(player);
            unsigned int number = func_0013E670(&D_002CB950, count);
            player->stack.func_00144410(number);
            break;
        }
        case ACTION_CHAR_TO_ASCII: {
            char *text = func_00144628(player);
            player->stack.func_00144410(*text);
            func_00143C78(text);
            break;
        }
        case ACTION_ASCII_TO_CHAR: {
            int value = (int)func_00144578(player);
            char text[2];
            text[0] = value;
            text[1] = 0;
            player->stack.func_00144450(text, sizeof(text));
            break;
        }
        case ACTION_GET_TIME: {
            unsigned int time = ReadTimer0() / SCRIPT_TIMER_TICKS;
            player->stack.func_00144410(time - player->startTime);
            break;
        }
        case ACTION_GOTO_FRAME: {
            unsigned short frame = ReadUnalignedWord(code);
            code += 2;
            func_00241420("GotoFrame %d", frame);
            if (target) {
                target->nextFrame = frame;
                target->playbackFlags = PLAYBACK_JUMP | PLAYBACK_STOP;
            }
            break;
        }
        case ACTION_GET_URL: {
            char *url = func_00143C08(&code, 0);
            char *window = func_00143C08(&code, 0);
            if (target) {
                func_00144E40(target, url, window);
            }
            break;
        }
        // Both wait actions ignore the frame and the skip count, as if every frame were loaded.
        case ACTION_WAIT_FOR_FRAME:
            code += 3;
            break;
        case ACTION_SET_TARGET: {
            char *path = func_00143C08(&code, 0);
            func_00241420("SetTarget \"%s\"", path);
            target = func_001448A0(path, clip);
            break;
        }
        case ACTION_GOTO_LABEL: {
            char *label = func_00143C08(&code, 0);
            if (target) {
                int frame = func_00144D20(label, target);
                func_00241420("GotoLabel \"%s\" == %d", label, frame);
                if (frame >= 0) {
                    target->nextFrame = frame;
                    target->playbackFlags = PLAYBACK_JUMP | PLAYBACK_STOP;
                }
            }
            break;
        }
        case ACTION_WAIT_FOR_FRAME_2: {
            // Resolve an explicit path but discard the result.
            code++;
            char *text = func_00144628(player);
            const char *colon = func_00289624(text, ':');
            if (colon) {
                func_001449D0(text, colon - text, clip);
            }
            func_00143C78(text);
            break;
        }
        case ACTION_PUSH:
            while (code < next) {
                int type = *code++;
                if (type != SCRIPT_STRING) {
                    int word = ReadUnalignedWord(code);
                    float value;
                    memcpy(&value, &word, sizeof(value));
                    code += 4;
                    player->stack.func_00144410(value);
                } else {
                    int size;
                    char *text = func_00143C08(&code, &size);
                    player->stack.func_00144450(text, size);
                }
            }
            break;
        case ACTION_JUMP: {
            short offset = ReadUnalignedWord(code);
            code += 2;
            next += offset;
            break;
        }
        case ACTION_GET_URL_2: {
            (void)*code++;  // Ignore the URL flags.
            char *url = func_00144628(player);
            char *window = func_00144628(player);
            if (target) {
                func_00144E40(target, url, window);
            }
            func_00143C78(window);
            func_00143C78(url);
            break;
        }
        case ACTION_IF: {
            short offset = ReadUnalignedWord(code);
            code += 2;
            int type;
            const void *value;
            player->stack.Pop(&type, &value);
            if (func_00143C98(type, value)) {
                next += offset;
            }
            break;
        }
        case ACTION_CALL: {
            char *text = func_00144628(player);
            Class_002BF4C0 *found = target;
            func_00241420("CallFrame \"%s\"", text);
            const char *rest = text;
            const char *colon = func_00289624(text, ':');
            if (colon) {
                found = func_001449D0(text, colon - text, clip);
                rest = colon + 1;
            }
            if (found) {
                int frame = func_00144DE8(rest, found);
                if (frame >= 0 && frame < found->data->frameCount) {
                    for (unsigned int i = 0; i < found->data->recordCount; i++) {
                        ScriptFrame *record = &found->data->frames[i];
                        if (frame == record->frame) {
                            for (unsigned int j = 0; j < record->actionCount; j++) {
                                func_001452F8(record->actions[j].code, found);
                            }
                            break;
                        }
                        if (frame < record->frame) {
                            break;
                        }
                    }
                }
            }
            func_00143C78(text);
            break;
        }
        case ACTION_GOTO_FRAME_2: {
            int play = *code++;
            char *text = func_00144628(player);
            func_00241420("GotoExpression \"%s\" (%s)", text, play ? "PLAY" : "STOP");
            Class_002BF4C0 *found = target;
            const char *rest = text;
            const char *colon = func_00289624(text, ':');
            if (colon) {
                found = func_001449D0(text, colon - text, clip);
                rest = colon + 1;
            }
            if (found) {
                int frame = func_00144DE8(rest, found);
                if (frame >= 0) {
                    found->nextFrame = frame;
                    found->playbackFlags = play ? PLAYBACK_JUMP | PLAYBACK_PLAY : PLAYBACK_JUMP | PLAYBACK_STOP;
                }
            }
            func_00143C78(text);
            break;
        }
        default:
            // Unknown actions do nothing. The padded label at the loop's step suggests an assert.
            GAME_ASSERT();
        }
    }
}
