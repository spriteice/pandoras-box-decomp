// @addr 0x29BB90 @size 0x14
// Single relocated argument to a frame-deregistration tail call.
extern void *D_002A618C[];
extern void *__deregister_frame_info(void **table);

void sn_dereg_frame(void) {
    __deregister_frame_info(D_002A618C);
}
