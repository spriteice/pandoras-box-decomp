// @addr 0x29BB78 @size 0x18
// Two relocated arguments to a frame-registration tail call.
extern void *D_002A618C[];
extern char D_0032E830[];
extern void __register_frame_info_table(void **table, void *object);

void sn_reg_frame(void) {
    __register_frame_info_table(D_002A618C, D_0032E830);
}
