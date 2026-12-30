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
    virtual int Slot3(const char *text, const char *target, int number);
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

// A clip, the kind of object that a path can name.
struct Class_002BF4C0 : Class_002BF4E0 {
    const char *name;              // 0x8  or null
    int playing;                   // 0xC
    unsigned int frame;            // 0x10  starts at -1 before the first update
    int nextFrame;                 // 0x14
    int playbackFlags;             // 0x18  1 play, 2 stop, 0x81 and 0x82 the same with a jump to
                                   //       nextFrame. Each update clears it.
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
    unsigned char padCE4[0x4C];
    Class_002BF4C0 *current;       // 0xD30  clip for slots 1 to 3, cleared after the call
    int quality;                   // 0xD34  0 to 2, initially 2
};

const int SCRIPT_MAX_QUALITY = 2;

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
extern "C" void func_00144E40(Class_002BF4C0 *object, const char *url, const char *target);
extern "C" void func_00144F18(Class_002BF4C0 *clip, int property, int *type, const void **value);
extern "C" void func_001451E0(Class_002BF4C0 *clip, int property, int type, const void *data);
extern "C" void func_001452F0(const char *text);

// The nearest clip, starting with the object itself and going up through its parents.
extern "C" Class_002BF4C0 *func_00149B10(Class_002BF4E0 *object);

// The name of the variable that holds the result of the last command.
extern char D_00304948[0x40];

#endif
