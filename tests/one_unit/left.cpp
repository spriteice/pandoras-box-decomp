const char *left(int value) {
    if (value)
        return "left string";
    if (0)
        return "unused string";
    return "shared string";
}

const float *increase(int value) {
    static const float weight = 3.14159f;
    return adjust(value) ? &weight : 0;
}
