// differs: abnormal
float reciprocal(float value) {
    float result;
    asm volatile("mfc1 $8, %0; qmtc2 $8, $vf1; vdiv Q, $vf0w, $vf1x" : : "f" (value) : "$8");
#ifndef NONMATCHING
    asm volatile("vwaitq");
#endif
    asm volatile("cfc2 $8, $vi22; mtc1 $8, %0" : "=f" (result) : : "$8");
    return result;
}
