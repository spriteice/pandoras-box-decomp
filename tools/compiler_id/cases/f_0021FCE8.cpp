// @addr 0x21FCE8 @size 0x38
// Float: count a global timer down and report when it runs out.
extern float D_0029E5A4;
extern float D_0029C64C;

extern "C" int func_0021FCE8() {
    D_0029E5A4 -= D_0029C64C;
    return D_0029E5A4 <= 0.0f;
}
