#ifndef GAME_CONTEXTSERVER_H
#define GAME_CONTEXTSERVER_H

#include "game/serverManager.h"

// The context server file adds the key used to find a server within its wad.
struct ContextServerFile : ItemServerFile {
    unsigned int unk30;             // 0x30
};

// The context server's own record. One made by its manager without a file ends
// before the last word, but the server reads it all the same.
struct ContextServerRecord : ItemServerRecord {
    unsigned int unk4C;             // 0x4C

    // The server of a named context record is a context server.
    Class_002C0620 *Server() const {
        return static_cast<Class_002C0620 *>(server);
    }

    // Copy the key after the base has copied both names.
    ContextServerRecord(const ContextServerFile *file, const char *own)
        : ItemServerRecord(file->tag & 0xFFFF, (file->tag >> 16) & 0xFFF,
                           file->unk8, file->unkC, file->magic, file->unshared,
                           file->parentName, own), unk4C(file->unk30) {}
};

// The file stores an array of these before its table of names.
struct AttachmentElement {
    // 0x4000 resets the axes to a scaled identity. Then 0x2000 rebuilds
    // them from the y and w rows. Both keep the length of the x axis.
    unsigned int unk0;              // 0x0
    short unk4;                     // 0x4 first child index
    short unk6;                     // 0x6 next sibling index
    short unk8;                     // 0x8 parent index
    short unkA;                     // 0xA
    float unkC;                     // 0xC

    // The original sets the three middle halfwords, last one first, before the
    // other fields.
    AttachmentElement() {
        unk4 = unk6 = unk8 = -1;
        unkA = -1;
        unkC = -2147483648.0f;
        unk0 = 0;
    }
};

// Both file formats name the attached object before their own data.
struct ContextFile : ItemHeader {
    char subName[24];               // 0x4
};

struct ServerFile : ContextFile {
    ContextParams params;           // 0x1C
};

struct AttachmentName {
    char name[24];                  // 0x0
};

struct AttachmentFile : ContextFile {
    unsigned int count;             // 0x1C
    unsigned int unk20;             // 0x20
    unsigned int unk24;             // 0x24
    unsigned int poseOffset;        // 0x28
    AttachmentElement elements[1];  // 0x2C

    const AttachmentName *Names() const {
        return (const AttachmentName *)(elements + count);
    }

    const AttachmentSource *Pose() const {
        return (const AttachmentSource *)((const char *)this + poseOffset);
    }
};

// The original was probably a template over the element type. Several classes
// have a destructor with the same code. The array remembers its heap even when
// it is empty.
struct Class_002C2E18 {
    unsigned int count;             // 0x0
    AttachmentElement *data;        // 0x4
    Heap *heap;                     // 0x8

    Class_002C2E18(Heap *heap) : data(0), heap(heap) {}
    virtual ~Class_002C2E18() {}

    // Restore the caller's heap after constructing the elements.
    AttachmentElement *Allocate(unsigned int length) {
        Heap *old = func_0013E090();
        if (old) {
            func_0013E0C0(heap ? heap : D_0032F198);
        }
        AttachmentElement *elements = length ? new AttachmentElement[length] : 0;
        if (old) {
            func_0013E0C0(old);
        }
        return elements;
    }
};

// This array owns a copy of the entries from the file.
struct Class_002BF448 : Class_002C2E18 {
    // Slot14 matches only with the heap as a default argument.
    Class_002BF448(unsigned int length = 0, Heap *heap = func_0013E090())
        : Class_002C2E18(heap) {
        count = length;
        if (length) {
            data = Allocate(length);
        }
    }

    // Slot10 reads the count before it asks for the heap, so the heap is not a
    // default argument here.
    Class_002BF448(unsigned int length, const AttachmentElement *source)
        : Class_002C2E18(func_0013E090()) {
        count = length;
        if (length) {
            data = Allocate(length);
            func_00289294(data, source, length * sizeof(AttachmentElement));
        }
    }

    // Release the array before returning to the base destructor.
    virtual ~Class_002BF448() {
        delete[] data;
    }
};

// The type 4 record holds the elements and their initial pose.
struct AttachmentRecord : ContextHeader {
    Class_002BF448 elements;        // 0x24
    unsigned int *hashes;           // 0x34
    AttachmentSource *pose;         // 0x38
    unsigned int unk3C;             // 0x3C
    unsigned int unk40;             // 0x40

    AttachmentRecord() {}
    AttachmentRecord(const AttachmentFile *file);
};

#endif
