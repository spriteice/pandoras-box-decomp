#include "game/ringBuffer.h"

// Copy the next n bytes, in two parts when they wrap, and return where they
// started in the buffer. Only the instruction order shows the assert.
char *ringBuffer::GetBytes(int n, char *dst) {
    GAME_ASSERT();
    char *src = buffer + read;
    if (read + n > size) {
        int first = size - read;
        memcpy_asm(dst, src, first);
        memcpy_asm(dst + first, buffer, n - first);
    } else {
        memcpy_asm(dst, src, n);
    }
    read = (read + n) % size;
    count -= n;
    return src;
}
