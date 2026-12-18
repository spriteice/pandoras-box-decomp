// @addr 0x172870 @size 0x44
// Float: int/float conversion both ways, float argument in $f12.
extern float D_00334ED4;
extern float D_0029C370;
extern float D_0029C374;

extern "C" void func_00172870(int t, float dt) {
    D_0029C370 += (float)(t - (int)D_00334ED4) * dt;
    D_0029C374 += dt;
}
