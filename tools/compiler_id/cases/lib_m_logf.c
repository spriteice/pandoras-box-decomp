// @addr 0x287470 @size 0x148
// Save integer and floating registers across calls and handle log exceptions.
struct Exception {
    int type;
    const char *name;
    double arg1, arg2, result;
    int error;
};
extern int D_002C59E0;
extern const double D_002C59D8;
extern float __ieee754_logf(float x);
extern int isnanf(float x);
extern int matherr(struct Exception *exception);
extern int *__errno(void);

float logf(float x) {
    float result = __ieee754_logf(x);
    int mode = D_002C59E0;
    struct Exception exception;
    if (mode == -1 || isnanf(x) || x > 0.0f) {
        return result;
    }
    exception.error = 0;
    exception.name = "logf";
    exception.arg1 = exception.arg2 = x;
    if (mode == 0) {
        exception.result = -3.4028234663852886e38;
    } else {
        exception.result = -D_002C59D8;
    }
    if (x == 0.0f) {
        exception.type = 2;
        if (D_002C59E0 == 2) {
            *__errno() = 34;
        } else if (!matherr(&exception)) {
            *__errno() = 33;
        }
    } else {
        exception.type = 1;
        if (D_002C59E0 == 2 || !matherr(&exception)) {
            *__errno() = 33;
        }
    }
    if (exception.error) {
        *__errno() = exception.error;
    }
    return exception.result;
}
