// @addr 0x17A940 @size 0x70
// sys::Boot2: a run of init calls. Checks argument-setup scheduling around
// the one call that takes arguments (lui before addiu in the original).
extern "C" {
void func_00175978();
void func_00175CD0();
void func_0017E530();
void func_0017BFF0();
void func_00131A58();
void func_00118798();
int AddDmacHandler(int channel, void (*handler)(), int next);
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
    AddDmacHandler(8, handler_00157358, 0);
    func_00182810();
    func_0021C788();
    func_0017D778();
}
