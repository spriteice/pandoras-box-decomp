#ifndef GAME_BITS_H
#define GAME_BITS_H

// Count the leading bits that equal the sign bit, without the sign bit itself.
// The instruction also counts the register's second word, which nothing reads.
inline int LeadingSignBits(int value) {
    int count;
    asm("plzcw %0, %1" : "=r"(count) : "r"(value));
    return count;
}

// The number of the only bit set in a word.
inline int BitNumber(int bit) {
    if (bit < 0) {
        return 31;
    }
    return 30 - LeadingSignBits(bit);
}

#endif
