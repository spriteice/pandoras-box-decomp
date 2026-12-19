// @addr 0x283668 @size 0x58
// Walk a global function table, advancing its cursor before each call.
typedef void (*Destructor)(void);
extern Destructor *D_002A39AC;

void __do_global_dtors(void) {
    while (*D_002A39AC) {
        (*D_002A39AC++)();
    }
}
