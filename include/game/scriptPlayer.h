#ifndef GAME_SCRIPTPLAYER_H
#define GAME_SCRIPTPLAYER_H

#include "game/scriptValue.h"

struct Class_002BF4C0;
struct ScriptPlayer;

// The player picks a handler by prefix. Class_002BA4B0 registers as "PS2_"
// and adds a virtual destructor after these five slots. func_001B7CE0 registers one
// handler with up to three players, whose lists then share its next and commandCount.
struct Class_002C2E30 {
    const char *name;              // 0x0  not a copy
    int nameLength;                // 0x4
    int commandCount;              // 0x8  commands since it was last registered
    Class_002C2E30 *next;          // 0xC

    // Get and set a variable by the text after the prefix. Zero means success.
    virtual int Slot1(const char *text, int *type, char **value);
    virtual int Slot2(const char *text, int type, const void *data);
    // Run a command. The player ignores the return code.
    virtual int Slot3(const char *text, const char *arguments, int number);
    // The result of the command with this number as text, or null.
    virtual char *Slot4(int number);
    // Update the handler before the player visits the clips.
    virtual void Slot5();
};

const int SCRIPT_NO_LABEL = 0xFFFF;

struct ScriptAction {
    unsigned int size;             // 0x0  bytes of code
    unsigned char *code;           // 0x4
};

// A frame that has actions or a label.
struct ScriptFrame {
    unsigned short frame;          // 0x0
    unsigned short actionCount;    // 0x2
    ScriptAction *actions;         // 0x4
    unsigned short label;          // 0x8  offset in the movie's strings, or SCRIPT_NO_LABEL
};

// A child keeps the last placement at or before the current frame.
struct ScriptPlacement {
    unsigned short frame;          // 0x0
    unsigned short character;      // 0x2  index in the movie, zero removes the child
    unsigned short matrix;         // 0x4  index in the movie, zero keeps the clip's own
    unsigned short colorTransform; // 0x6  the same
    unsigned short name;           // 0x8  string offset or 0xFFFF
};

struct ScriptChildTrack {
    unsigned short depth;          // 0x0
    unsigned short placementCount; // 0x2
    ScriptPlacement *placements;   // 0x4
};

// What the movie's data says about a clip. Class_002BF460 seems to use it too.
struct ScriptClipData {
    unsigned short frameCount;     // 0x0  all frames
    unsigned short childCount;     // 0x2
    unsigned short recordCount;    // 0x4  entries in frames
    unsigned char pad6[0xA];
    ScriptChildTrack *tracks;      // 0x10
    ScriptFrame *frames;           // 0x14
};

struct ScriptMovie {
    unsigned char pad0[0x40];
    ScriptClipData *clips;         // 0x40
    ScriptClipData *root;          // 0x44
    unsigned char pad48[0x10];
    unsigned short stringBytes;    // 0x58
    char *strings;                 // 0x5C
};

// An object on the player's stage.
struct Class_002BF4E0 {
    Class_002BF4E0 *parent;        // 0x0
    // 0x4  vtable pointer

    virtual ~Class_002BF4E0();
    // Whether the object is a Class_002BF4C0, which has a name, variables and children.
    virtual int Slot2();
};

struct ScriptChild {
    Class_002BF4E0 *object;        // 0x0  or null
    ScriptPlacement *placement;    // 0x4  or null
};

// Flash's numbers for the properties of a clip.
enum ScriptProperty {
    PROPERTY_X = 0,
    PROPERTY_Y = 1,
    PROPERTY_X_SCALE = 2,
    PROPERTY_Y_SCALE = 3,
    PROPERTY_CURRENT_FRAME = 4,
    PROPERTY_TOTAL_FRAMES = 5,
    PROPERTY_ALPHA = 6,
    PROPERTY_VISIBLE = 7,
    PROPERTY_WIDTH = 8,
    PROPERTY_HEIGHT = 9,
    PROPERTY_ROTATION = 10,
    PROPERTY_TARGET = 11,
    PROPERTY_FRAMES_LOADED = 12,
    PROPERTY_NAME = 13,
    PROPERTY_DROP_TARGET = 14,
    PROPERTY_URL = 15,
    PROPERTY_HIGH_QUALITY = 16,
    PROPERTY_FOCUS_RECT = 17,
    PROPERTY_SOUND_BUFFER_TIME = 18,
};

// Without a flag a playing clip also moves to nextFrame. PLAYBACK_STOP alone keeps the
// frame. PLAYBACK_JUMP moves there before stopping, and queues the frame's actions even
// if the frame stays the same.
const int PLAYBACK_PLAY = 1;
const int PLAYBACK_STOP = 2;
const int PLAYBACK_JUMP = 0x80;

// A clip, the kind of object that a path can name.
struct Class_002BF4C0 : Class_002BF4E0 {
    const char *name;              // 0x8  or null
    int playing;                   // 0xC
    unsigned int frame;            // 0x10  starts at -1 before the first update
    int nextFrame;                 // 0x14
    int playbackFlags;             // 0x18  PLAYBACK_PLAY or PLAYBACK_STOP, optionally with
                                   //       PLAYBACK_JUMP. Cleared when processed.
    ScriptClipData *data;          // 0x1C
    ScriptPlayer *player;          // 0x20
    ScriptVariableTable variables; // 0x24
    ScriptChild *children;         // 0x28
    unsigned int dropShadowColor;  // 0x2C  set by the DropShadowColor handler
    float dropShadowOffset;        // 0x30  scaled by the font size when drawing text
    int visible;                   // 0x34
    float x;                       // 0x38
    float y;                       // 0x3C
    float xScale;                  // 0x40  percent
    float yScale;                  // 0x44  percent
    float width;                   // 0x48
    float height;                  // 0x4C
    float alpha;                   // 0x50
    float rotation;                // 0x54  degrees

    virtual ~Class_002BF4C0();
    virtual int Slot2();
};

// The object that runs the scripts, a name of ours. func_00146158 empties the stack once
// before it runs all queued scripts, or drops them if the word at 0xCFC is set. The last 8
// of its 0xD40 bytes are not described.
struct ScriptPlayer {
    unsigned char pad0[0xC8];
    ScriptStack stack;             // 0xC8
    ScriptMovie *movie;            // 0xCD0
    Class_002BF4C0 *root;          // 0xCD4
    unsigned char padCD8[8];
    Class_002C2E30 *handlers;      // 0xCE0
    unsigned char padCE4[0xC];
    unsigned int startTime;        // 0xCF0  timer 0 ticks divided by SCRIPT_TIMER_TICKS
    unsigned char padCF4[0x3C];
    Class_002BF4C0 *current;       // 0xD30  clip for slots 1 to 3, cleared after the call
    int quality;                   // 0xD34  0 to 2, initially 2
};

const int SCRIPT_MAX_QUALITY = 2;

// Flash's numbers for the actions the interpreter knows. Those from 0x80 have a length.
enum ScriptActionCode {
    ACTION_NEXT_FRAME = 0x04,
    ACTION_PREVIOUS_FRAME = 0x05,
    ACTION_PLAY = 0x06,
    ACTION_STOP = 0x07,
    ACTION_TOGGLE_QUALITY = 0x08,
    ACTION_ADD = 0x0A,
    ACTION_SUBTRACT = 0x0B,
    ACTION_MULTIPLY = 0x0C,
    ACTION_DIVIDE = 0x0D,
    ACTION_EQUALS = 0x0E,
    ACTION_LESS = 0x0F,
    ACTION_AND = 0x10,
    ACTION_OR = 0x11,
    ACTION_NOT = 0x12,
    ACTION_STRING_EQUALS = 0x13,
    ACTION_STRING_LENGTH = 0x14,
    ACTION_STRING_EXTRACT = 0x15,
    ACTION_POP = 0x17,
    ACTION_TO_INTEGER = 0x18,
    ACTION_GET_VARIABLE = 0x1C,
    ACTION_SET_VARIABLE = 0x1D,
    ACTION_SET_TARGET_2 = 0x20,
    ACTION_STRING_ADD = 0x21,
    ACTION_GET_PROPERTY = 0x22,
    ACTION_SET_PROPERTY = 0x23,
    ACTION_TRACE = 0x26,
    ACTION_STRING_LESS = 0x29,
    ACTION_RANDOM_NUMBER = 0x30,
    ACTION_CHAR_TO_ASCII = 0x32,
    ACTION_ASCII_TO_CHAR = 0x33,
    ACTION_GET_TIME = 0x34,
    ACTION_GOTO_FRAME = 0x81,
    ACTION_GET_URL = 0x83,
    ACTION_WAIT_FOR_FRAME = 0x8A,
    ACTION_SET_TARGET = 0x8B,
    ACTION_GOTO_LABEL = 0x8C,
    ACTION_WAIT_FOR_FRAME_2 = 0x8D,
    ACTION_PUSH = 0x96,
    ACTION_JUMP = 0x99,
    ACTION_GET_URL_2 = 0x9A,
    ACTION_IF = 0x9D,
    ACTION_CALL = 0x9E,
    ACTION_GOTO_FRAME_2 = 0x9F,
};
const int ACTION_HAS_LENGTH = 0x80;

extern "C" void func_00144680(ScriptPlayer *player, const char *name, Class_002C2E30 *handler);
extern "C" Class_002C2E30 *func_00144730(ScriptPlayer *player, const char *text);
extern "C" void func_00144790(ScriptPlayer *player);
extern "C" Class_002BF4C0 *func_001447E0(const char *name, Class_002BF4C0 *object);
extern "C" Class_002BF4C0 *func_001448A0(const char *path, Class_002BF4C0 *object);
extern "C" Class_002BF4C0 *func_001449D0(const char *text, int length, Class_002BF4C0 *object);
extern "C" int func_00144A20(Class_002BF4C0 *object, const char *name, int *type, char **value);
extern "C" int func_00144BE8(Class_002BF4C0 *object, const char *name, int type, const void *data);
extern "C" int func_00144D20(const char *label, Class_002BF4C0 *object);
extern "C" int func_00144DE8(const char *text, Class_002BF4C0 *object);
extern "C" void func_00144E40(Class_002BF4C0 *object, const char *url, const char *window);
extern "C" void func_00144F18(Class_002BF4C0 *clip, int property, int *type, const void **value);
extern "C" void func_001451E0(Class_002BF4C0 *clip, int property, int type, const void *data);
extern "C" void func_001452F0(const char *text);

extern "C" void func_001452F8(unsigned char *code, Class_002BF4E0 *object);

// The nearest clip, starting with the object itself and going up through its parents.
extern "C" Class_002BF4C0 *func_00149B10(Class_002BF4E0 *object);

// The name of the variable that holds the result of the last command.
extern char D_00304948[0x40];

#endif
