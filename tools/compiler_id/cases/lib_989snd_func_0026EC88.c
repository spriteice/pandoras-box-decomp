// @addr 0x26EC88 @size 0x50
// Conditional address masking and mixed-width stores into a DMA tag.
struct Tag {
    unsigned short count;
    unsigned char unk2;
    unsigned char id;
    unsigned int address;
};
extern unsigned int D_0030A600;
extern struct Tag *D_0030A604;

void func_0026EC88(unsigned int address, struct Tag *tag) {
    if (!D_0030A600) {
        D_0030A600 = address;
        D_0030A604 = tag;
    } else {
        unsigned int next = D_0030A600 & 0xcfffffff;
        if (next & 0xc0000000) {
            next += 0x40000000;
        }
        tag->address = next;
        tag->id = 0x20;
        D_0030A600 = address;
    }
}
