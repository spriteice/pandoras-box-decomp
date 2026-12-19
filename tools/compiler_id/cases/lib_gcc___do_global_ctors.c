// @addr 0x2836C0 @size 0xB0
// Scan for a sentinel and call constructors in reverse order.
typedef void (*Constructor)(void);
extern Constructor D_002A616C[];

void __do_global_ctors(void) {
    long count = (int)D_002A616C[0];
    int i;
    if (count == -1) {
        count = 0;
        while (D_002A616C[count + 1]) {
            count++;
        }
    }
    for (i = count; i; i--) {
        D_002A616C[i]();
    }
}
