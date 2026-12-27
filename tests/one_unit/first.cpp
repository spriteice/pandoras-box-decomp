int omitted(int value) {
    static int total;
    static int step = 2;
    total += step++;
    return total + value;
}

const char *first() {
    return "shared string";
}

Operation earlier() {
    return twice;
}
