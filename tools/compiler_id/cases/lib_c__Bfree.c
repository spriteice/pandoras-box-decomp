// @addr 0x292810 @size 0x38
// Null guard and insertion into an indexed list of free big integers.
struct Bigint {
    struct Bigint *next;
    int index;
};
struct Reent {
    char pad0[0x4c];
    struct Bigint **freeLists;
};

void _Bfree(struct Reent *state, struct Bigint *number) {
    if (number) {
        int index = number->index;
        number->next = state->freeLists[index];
        state->freeLists[index] = number;
    }
}
