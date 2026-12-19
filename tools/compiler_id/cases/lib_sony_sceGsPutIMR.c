// @addr 0x279DF0 @size 0x40
// Preserve the new and old interrupt masks across two kernel calls.
extern int GsGetIMR(void);
extern int GsPutIMR(int mask);

int sceGsPutIMR(int mask) {
    int old = GsGetIMR();
    GsPutIMR(mask);
    return old;
}
