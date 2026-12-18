// @addr 0x17C418 @size 0x24
// Float: clear six floats and return the pointer. A chained assignment keeps
// 0.0 in $f0 for every store; separate assignments become integer `sw $0`.
struct Float6 {
    float m[6];
};

extern "C" Float6 *func_0017C418(Float6 *v) {
    v->m[0] = v->m[1] = v->m[2] = v->m[3] = v->m[4] = v->m[5] = 0.0f;
    return v;
}
