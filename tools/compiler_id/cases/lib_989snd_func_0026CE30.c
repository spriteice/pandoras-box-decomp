// @addr 0x26CE30 @size 0x68
// Indirect callback, two saved registers and a polling loop.
typedef void (*Callback)(int);
extern Callback D_0030A328;
extern int D_0030A450;
extern void func_0026E540(Callback callback, int arg);
extern void func_0026D330(void);

void func_0026CE30(void) {
    D_0030A328(0);
    func_0026E540(D_0030A328, 0);
    while (!D_0030A450) {
        func_0026D330();
    }
}
