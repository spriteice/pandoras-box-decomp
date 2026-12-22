const char *right() {
    return "shared string";
}

const float *decrease(int value) {
    static const float weight = 3.14159f;
    return adjust(value) ? &weight : 0;
}

Operation later() {
    return twice;
}

int dispatch(int value) {
    switch (value) {
    case 0:
    case 2:
        return 3;
    case 1:
    case 4:
        return 5;
    case 3:
    case 5:
    case 6:
        return 7;
    default:
        return 0;
    }
}

#ifndef PARTIAL
int lastOrdinary(int value) {
    return value - 1;
}
#endif
