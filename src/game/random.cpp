#include "game/random.h"
#include "game/Class_002BA1B0.h"

// Seed from the frame counter and return the seed.
extern "C" unsigned int func_0013E3E0(Random *random) {
    unsigned int seed = D_0032ED58 + 46183644U;
    func_0013E420(random, seed);
    return seed;
}

// Split the seed into the two ranges accepted by RANMAR.
extern "C" void func_0013E420(Random *random, unsigned int seed) {
    func_0013E460(random, seed % 31329, (seed / 31329) % 30082);
}

// Marsaglia and Zaman's RANMAR. Build each of the 97 fractions one bit at a time.
// The outer loop's head is padded at 0013E4C0.
extern "C" void func_0013E460(Random *random, unsigned int ij, unsigned int kl) {
    int i = (ij / 177) % 177 + 2;
    int j = ij % 177 + 2;
    int k = (kl / 169) % 178 + 1;
    int l = kl % 169;
    for (int ii = 1; ii <= 97; ii++) {
        float s = 0.0f;
        float t = 0.5f;
        for (int bit = 0; bit < 24; bit++) {
            int m = ((i * j) % 179) * k % 179;
            i = j;
            j = k;
            k = m;
            l = (53 * l + 1) % 169;
            if ((l * m) % 64 >= 32) {
                s += t;
            }
            t *= 0.5f;
        }
        random->u[ii] = s;
    }
    random->c = 362436.0f / 16777216.0f;
    random->cd = 7654321.0f / 16777216.0f;
    random->cm = 16777213.0f / 16777216.0f;
    random->i97 = 97;
    random->j97 = 33;
}

// Advance both RANMAR sequences and wrap their difference into [0, 1).
extern "C" float func_0013E5C0(Random *random) {
    int i = random->i97;
    int j = random->j97;
    float c = random->c;
    float value = random->u[i] - random->u[j];
    if (value < 0.0f) {
        value += 1.0f;
    }
    random->u[i] = value;
    if (--i == 0) {
        i = 97;
    }
    if (--j == 0) {
        j = 97;
    }
    c -= random->cd;
    if (c < 0.0f) {
        c += random->cm;
    }
    value -= c;
    if (value < 0.0f) {
        value += 1.0f;
    }
    random->c = c;
    random->i97 = i;
    random->j97 = j;
    return value;
}

// Scale the number to the count and drop the fraction.
extern "C" int func_0013E670(Random *random, unsigned int count) {
    return (int)(func_0013E5C0(random) * count);
}
