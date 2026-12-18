// @addr 0x18E460 @size 0x34
// Float: store four constants (li.s expansion through $at).
struct Params {
    char m_pad[0x18];
    float m_18;
    float m_1C;
    float m_20;
    float m_24;
};

extern "C" void func_0018E460(Params *p) {
    p->m_18 = 8.0f;
    p->m_1C = 4.0f;
    p->m_20 = 0.25f;
    p->m_24 = 0.5f;
}
