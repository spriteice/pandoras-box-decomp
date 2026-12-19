// @addr 0x2743F0 @size 0x40
// Large stack buffer and a saved context across a variadic call.
struct Mpeg;
extern int sceSnprintf(char *dst, int size, const char *format, ...);
extern void _sceMpegError(struct Mpeg *mpeg, const char *message);

void _sceMpegError1(struct Mpeg *mpeg, const char *format, int arg) {
    char message[256];
    sceSnprintf(message, sizeof(message), format, arg);
    _sceMpegError(mpeg, message);
}
