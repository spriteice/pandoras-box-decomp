#ifndef GAME_VECTOR_H
#define GAME_VECTOR_H

#include "game/assert.h"

typedef unsigned int Quadword __attribute__((mode(TI)));

struct Vector {
    Quadword q;                    // 0x0
};

struct Matrix {
    Vector x;                      // 0x0
    Vector y;                      // 0x10
    Vector z;                      // 0x20
    Vector w;                      // 0x30

    Matrix() {}

    // Only the order of the result stores in Multiply shows the assert.
    Matrix(const Vector &a, const Vector &b, const Vector &c, const Vector &d) {
        GAME_ASSERT();
        x = a;
        y = b;
        z = c;
        w = d;
    }
};

inline Vector UnitW() {
    Vector v;
    asm("vmove.xyzw %0, $vf0" : "=j"(v.q));
    return v;
}

inline Vector RotateComponents(const Vector &a) {
    Vector v;
    asm("vmr32.xyzw %0, %1" : "=j"(v.q) : "j"(a.q));
    return v;
}

// The assert aligns the target after the identity stores in func_0012FD28.
inline void SetIdentity(Matrix &m) {
    GAME_ASSERT();
    Vector w = UnitW();
    Vector z = RotateComponents(w);
    Vector y = RotateComponents(z);
    Vector x = RotateComponents(y);
    m.x = x;
    m.y = y;
    m.z = z;
    m.w = w;
}

// Form one row as the weighted sum of the four input rows. The first three
// instructions write VU0's accumulator and the last reads it.
inline Quadword MultiplyRow(Quadword x, Quadword y, Quadword z, Quadword w, Quadword row) {
    register int acc asm("accum");
    Quadword result;
    asm("vmulax.xyzw ACC, %1, %2x" : "=a"(acc) : "j"(x), "j"(row));
    asm("vmadday.xyzw ACC, %1, %2y" : "=a"(acc) : "j"(y), "j"(row), "0"(acc));
    asm("vmaddaz.xyzw ACC, %1, %2z" : "=a"(acc) : "j"(z), "j"(row), "0"(acc));
    asm("vmaddw.xyzw %0, %1, %2w" : "=j"(result) : "j"(w), "j"(row), "a"(acc));
    return result;
}

// Only the instruction order shows the asserts separating the two sets of
// loads from the caller, each other and the arithmetic.
inline Matrix Multiply(const Matrix &a, const Matrix &b) {
    GAME_ASSERT();
    Quadword ax = a.x.q, ay = a.y.q, az = a.z.q, aw = a.w.q;
    GAME_ASSERT();
    Quadword bx = b.x.q, by = b.y.q, bz = b.z.q, bw = b.w.q;
    GAME_ASSERT();
    Matrix product;
    product.x.q = MultiplyRow(ax, ay, az, aw, bx);
    product.y.q = MultiplyRow(ax, ay, az, aw, by);
    product.z.q = MultiplyRow(ax, ay, az, aw, bz);
    product.w.q = MultiplyRow(ax, ay, az, aw, bw);
    return Matrix(product.x, product.y, product.z, product.w);
}

#endif
