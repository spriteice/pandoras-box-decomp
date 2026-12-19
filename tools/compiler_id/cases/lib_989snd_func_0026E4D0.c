// @addr 0x26E4D0 @size 0x70
// Parallel indexed arrays in a loop bracketed by interrupt calls.
typedef void (*Callback)(int);
extern Callback D_0030A588[8];
extern int D_0030A5A8[8];
extern int DIntr(void);
extern int EIntr(void);

void func_0026E4D0(Callback callback) {
    int i;
    DIntr();
    for (i = 0; i < 8; i++) {
        if (D_0030A588[i] == callback) {
            D_0030A588[i] = 0;
            D_0030A5A8[i] = 0;
        }
    }
    EIntr();
}
