// @addr 0x28B648 @size 0x60
// Recursive lock with two saved registers and a conditional semaphore wait.
extern int GetThreadId(void);
extern int WaitSema(int id);
extern int D_002A45F8;
extern int D_002A45FC;
extern int D_002A4B80;

void func_0028B648(void) {
    int thread = GetThreadId();
    if (D_002A45F8 == thread) {
        D_002A45FC++;
    } else {
        WaitSema(D_002A4B80);
        D_002A45F8 = thread;
        D_002A45FC++;
    }
}
