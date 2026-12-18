// @addr 0x16B120 @size 0xD0
// ringBuffer::GetBytes, 0x0016B120, size 0xD0.
//
// NON-MATCHING: 38 of 52 instructions with ee-gcc 2.95.3-136 at -Os. Register
// allocation and everything after the first call match; the order of the
// prologue saves and the first three loads does not. Not part of the build.
// Used as the compiler-identification test case (see docs/compiler-survey.md).
//
// Field names and the signature are guesses from the code.

extern "C" void *memcpy_asm(void *dst, const void *src, int n);

struct ringBuffer {
    char *m_buf;   // 0x00
    int m_04;      // 0x04 (unused here)
    int m_read;    // 0x08
    int m_size;    // 0x0C
    int m_count;   // 0x10
    char *GetBytes(int n, char *dst);
};

char *ringBuffer::GetBytes(int n, char *dst) {
    char *src = m_buf + m_read;
    if (m_read + n > m_size) {
        int first = m_size - m_read;
        memcpy_asm(dst, src, first);
        memcpy_asm(dst + first, m_buf, n - first);
    } else {
        memcpy_asm(dst, src, n);
    }
    m_read = (m_read + n) % m_size;
    m_count -= n;
    return src;
}
