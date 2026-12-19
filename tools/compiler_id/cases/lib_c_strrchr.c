// @addr 0x28D3B8 @size 0x50
// Scan signed bytes, retaining the last match and testing the terminator.
char *strrchr(const char *s, int c) {
    const char *last = 0;
    c = (char)c;
    while (*s) {
        if (*s == c) {
            last = s;
        }
        s++;
    }
    if (*s != c) {
        return (char *)last;
    }
    return (char *)s;
}
