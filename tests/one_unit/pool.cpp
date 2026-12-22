// 32 KB of strings, so the two ends need different high halves. poll() loads
// each high half once for two low halves, so the assembler lists a low half
// after the other string's high half.
#define FOUR(text) text text text text

const char *near() {
    return "near string";
}

const char *filler() {
    return FOUR(FOUR(FOUR(FOUR(FOUR("thirty-two letters in a string. ")))));
}

int poll() {
    const volatile char &close = *"near string";
    const volatile char &distant = *"far string";
    int total = close;
    total += distant;
    total += close;
    total += distant;
    return total;
}
