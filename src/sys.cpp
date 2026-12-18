// sys: boot. sys::Boot2 runs the subsystem initialisers in order and installs
// an interrupt handler (cause 8). Matches with ee-gcc 2.95.3-136 -Os -G0
// -fno-exceptions.
extern "C" {
void func_00175978();
void func_00175CD0();
void func_0017E530();
void func_0017BFF0();
void func_00131A58();
void func_00118798();
int func_00293930(int cause, void (*handler)(), int next);
void func_00182810();
void func_0021C788();
void func_0017D778();
void handler_00157358();
}

namespace sys {
void Boot2();
}

void sys::Boot2() {
    func_00175978();
    func_00175CD0();
    func_0017E530();
    func_0017BFF0();
    func_00131A58();
    func_00118798();
    func_00293930(8, handler_00157358, 0);
    func_00182810();
    func_0021C788();
    func_0017D778();
}
