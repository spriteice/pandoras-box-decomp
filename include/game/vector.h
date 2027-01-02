#ifndef GAME_VECTOR_H
#define GAME_VECTOR_H

#include "game/assert.h"

typedef unsigned int Quadword __attribute__((mode(TI)));

struct Vector {
    Quadword q;                    // 0x0

    Quadword func_00239268() const;
    Quadword func_00239270() const;
    Quadword func_00239278() const;
};

// A rotation as a quaternion with w last.
struct Quaternion : Vector {
    Quaternion() {}
    Quaternion(Vector r0, Vector r1, Vector r2);
};

// Four independent random floats from 0 to about 1.
struct RandomVector : Vector {
    RandomVector();
};

struct Matrix {
    Vector x;                      // 0x0
    Vector y;                      // 0x10
    Vector z;                      // 0x20
    Vector w;                      // 0x30

    Matrix() {}

    // Only the order of the result stores in Multiply shows the assert.
    Matrix(Vector a, Vector b, Vector c, Vector d) {
        GAME_ASSERT();
        x = a;
        y = b;
        z = c;
        w = d;
    }
};

// func_00137508 loads each world matrix from memory again before it stores a
// copy. A plain assignment there reuses the rows still in registers.
inline void CopyMatrix(Matrix &out, const Matrix &m) {
    out = m;
}

inline Vector UnitW() {
    Vector v;
    asm("vmove.xyzw %0, $vf0" : "=j"(v.q));
    return v;
}

// The same as a packed value. func_00185318 stores it into a matrix without a copy.
inline Quadword PackedUnitW() {
    Quadword q;
    asm("vmove.xyzw %0, $vf0" : "=j"(q));
    return q;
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

// Accumulate the first three terms of a row product in VU0's ACC.
inline int AccumulateRows(Quadword x, Quadword y, Quadword z, Quadword row) {
    register int acc asm("accum");
    asm("vmulax.xyzw ACC, %1, %2x" : "=a"(acc) : "j"(x), "j"(row));
    asm("vmadday.xyzw ACC, %1, %2y" : "=a"(acc) : "j"(y), "j"(row), "0"(acc));
    asm("vmaddaz.xyzw ACC, %1, %2z" : "=a"(acc) : "j"(z), "j"(row), "0"(acc));
    return acc;
}

// Finish the product as a Vector. In func_00136BD8 the compiler moves
// the stores of these four temporaries out of the parent loop.
inline Vector MultiplyVector(Quadword x, Quadword y, Quadword z, Quadword w, Quadword row) {
    Vector result;
    int acc = AccumulateRows(x, y, z, row);
    asm("vmaddw.xyzw %0, %1, %2w" : "=j"(result.q) : "j"(w), "j"(row), "a"(acc));
    return result;
}

// Finish directly in a packed register for the walks in serverAttachment.
// A Vector here adds a stack copy for each row. Only the instruction order
// shows the assert. Each product is stored before the next row is loaded.
inline Quadword MultiplyRow(Quadword x, Quadword y, Quadword z, Quadword w, Quadword row) {
    Quadword result;
    int acc = AccumulateRows(x, y, z, row);
    asm("vmaddw.xyzw %0, %1, %2w" : "=j"(result) : "j"(w), "j"(row), "a"(acc));
    GAME_ASSERT();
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
    Vector x = MultiplyVector(ax, ay, az, aw, bx);
    Vector y = MultiplyVector(ax, ay, az, aw, by);
    Vector z = MultiplyVector(ax, ay, az, aw, bz);
    Vector w = MultiplyVector(ax, ay, az, aw, bw);
    return Matrix(x, y, z, w);
}

// Multiply all four components of two packed vectors.
inline Quadword Multiply(Quadword a, Quadword b) {
    Quadword q;
    asm("vmul.xyzw %0, %1, %2" : "=j"(q) : "j"(a), "j"(b));
    return q;
}

inline Vector Multiply(const Vector &a, const Vector &b) {
    Vector product;
    product.q = Multiply(a.q, b.q);
    return product;
}

// Multiply all four components by the x component of the scale.
inline Vector MultiplyX(const Vector &row, const Vector &scale) {
    Vector product;
    asm("vmulx.xyzw %0, %1, %2x" : "=j"(product.q) : "j"(row.q), "j"(scale.q));
    return product;
}

// Multiply all four components by the y component of the scale.
inline Vector MultiplyY(const Vector &row, const Vector &scale) {
    Vector product;
    asm("vmuly.xyzw %0, %1, %2y" : "=j"(product.q) : "j"(row.q), "j"(scale.q));
    return product;
}

// Multiply all four components by the z component of the scale.
inline Vector MultiplyZ(const Vector &row, const Vector &scale) {
    Vector product;
    asm("vmulz.xyzw %0, %1, %2z" : "=j"(product.q) : "j"(row.q), "j"(scale.q));
    return product;
}

// Scale the three axes independently, leaving the translation alone.
inline void ScaleAxes(Matrix &m, Vector scale) {
    m.x = MultiplyX(m.x, scale);
    m.y = MultiplyY(m.y, scale);
    m.z = MultiplyZ(m.z, scale);
}

// Scale each row's components and write it back before the next one.
inline void Scale(Matrix &m, const Vector &scale) {
    Matrix scaled;
    scaled.x = Multiply(m.x, scale);
    m.x = scaled.x;
    scaled.y = Multiply(m.y, scale);
    m.y = scaled.y;
    scaled.z = Multiply(m.z, scale);
    m.z = scaled.z;
    scaled.w = Multiply(m.w, scale);
    m.w = scaled.w;
}

// Join two floats in general registers. SN's compiler replaces %A<n> with 1 if
// it chose constraint alternative n and with 0 otherwise. Alternative 1 takes
// two constants and loads them here. In the others the operands are already in
// registers. The game's packs show the split: a zero beside another constant is
// an immediate load, a zero beside a variable a register move. The callers give
// the constraints, because no single set tried serves both. outHigh is for the
// high scratch and outRegs for the other two outputs.
#define PACK_PAIR(out, high, low, scratchHigh, scratchLow, outRegs, outHigh, inHigh, inLow) \
    asm(".if %A1\n\t" \
        "li.s %1, %3\n\t" \
        "li.s %2, %4\n\t" \
        "pcpyld %0, %1, %2\n\t" \
        ".else\n\t" \
        "pcpyld %0, %3, %4\n\t" \
        ".endif" \
        : outRegs(out), outHigh(scratchHigh), outRegs(scratchLow) \
        : inHigh(high), inLow(low))

// That the first alternative ties the operands to the scratch registers is a
// guess the code needs. Without it func_00130D28 and the constructor of
// Class_002BDC50 do not match.
inline void PackFloats(Quadword &q, float x, float y, float z, float w) {
    Quadword xy, zw, high, low;
    PACK_PAIR(xy, y, x, high, low, "=r,r,r", "=r,r,r", "1,F,r", "2,F,r");
    PACK_PAIR(zw, w, z, high, low, "=r,r,r", "=r,r,r", "1,F,r", "2,F,r");
    asm("ppacw %0, %1, %2" : "=r"(q) : "r"(zw), "r"(xy));
}

// Pack three components, with w 0. func_0013A570 converts its components from
// bytes. With the operands tied, ee-gcc stops there with an impossible reload.
// The scratch registers must be floats for it to match. That only the first
// pair keeps its high scratch apart from the inputs (=&r) is a guess the code
// needs. Without it func_0013CFF0 uses one zero twice where the game has two.
inline void PackFloats(Quadword &q, float x, float y, float z) {
    Quadword xy, zw;
    float high, low;
    PACK_PAIR(xy, y, x, high, low, "=r,r", "=&r,r", "r,F", "r,F");
    PACK_PAIR(zw, 0.0f, z, high, low, "=r,r", "=r,r", "r,F", "r,F");
    asm("ppacw %0, %1, %2" : "=r"(q) : "r"(zw), "r"(xy));
}

// Three components with w 0, for the rotation rows of func_001849A8. Here the first
// pair keeps its result and its low scratch apart from the inputs, and the high
// scratch may share. func_0013CFF0 needs it the other way round.
inline Vector RotationRow(float x, float y, float z) {
    Vector row;
    Quadword xy, zw;
    float high, low;
    PACK_PAIR(xy, y, x, high, low, "=&r,r", "=r,r", "r,F", "r,F");
    PACK_PAIR(zw, 0.0f, z, high, low, "=r,r", "=r,r", "r,F", "r,F");
    asm("ppacw %0, %1, %2" : "=r"(row.q) : "r"(zw), "r"(xy));
    return row;
}

// A row from floats. Unlike FloatVector it has no assert. func_001849A8 and
// func_00184F40 finish three rows before they store the first.
inline Vector Row(float x, float y, float z) {
    Vector row;
    PackFloats(row.q, x, y, z);
    return row;
}

inline Vector Row(float x, float y, float z, float w) {
    Vector row;
    PackFloats(row.q, x, y, z, w);
    return row;
}

// A vector built from floats. Vector itself has no written constructor, or
// func_00130370 would not match. Only the instruction order shows the asserts.
// The empty constructor is for HullShapeHit in ballHull.h.
struct FloatVector : Vector {
    FloatVector() {}

    FloatVector(float x, float y, float z, float w) {
        GAME_ASSERT();
        PackFloats(q, x, y, z, w);
    }

    FloatVector(float x, float y, float z) {
        GAME_ASSERT();
        PackFloats(q, x, y, z);
    }

    FloatVector(float scale) {
        GAME_ASSERT();
        PackFloats(q, scale, scale, scale, 1.0f);
    }
};

// Hand a component to wherever the compiler wants it: the FPU, a general
// register or memory. The game's shuffles are followed by all three, always
// directly. %A<n> is explained at PACK_PAIR.
#define COMPONENT_OUTPUT(source) \
    ".if %A0\n\tmtc1 " source ", %0\n\t.endif\n\t" \
    ".if %A1\n\tmove %0, " source "\n\t.endif\n\t" \
    ".if %A2\n\tsw " source ", %0\n\t.endif"

// The first component needs no shuffle, so the text writes the scratch register
// only in the last alternative. The game's code shows it all the same: func_00130D28
// does not match without it. The last alternative takes a value that is still in VU0
// to a general register, as for the coordinates that func_0013CFF0 packs. Other
// functions need it too. In the emitters' update the negated z leaves VU0 through
// another general register without it.
inline float GetX(Quadword q) {
    Quadword scratch;
    float value;
    asm(COMPONENT_OUTPUT("%2") "\n\t"
        ".if %A3\n\tqmfc2 %1, %2\n\tmove %0, %1\n\t.endif"
        : "=f,r,m,r"(value), "=r,r,r,r"(scratch) : "r,r,r,j"(q));
    return value;
}

// In the last alternative y and z go to x in VU0 before the transfer, by an
// addition to the zero in vf0. The other alternatives never write the VU0 scratch
// register. func_0013CFF0 shows it all the same: the squares that these getters
// read do not take over the register of the vector they are computed from.
inline float GetY(Quadword q) {
    Quadword scratch, lane;
    float value;
    asm(".if %A3\n\tvaddy.x %2, $vf0, %3y\n\tqmfc2 %1, %2\n\tmove %0, %1\n\t"
        ".else\n\tprot3w %1, %3\n\t.endif\n\t" COMPONENT_OUTPUT("%1")
        : "=f,r,m,r"(value), "=r,r,r,r"(scratch), "=j,j,j,j"(lane) : "r,r,r,j"(q));
    return value;
}

inline float GetZ(Quadword q) {
    Quadword scratch, lane;
    float value;
    asm(".if %A3\n\tvaddz.x %2, $vf0, %3z\n\tqmfc2 %1, %2\n\tmove %0, %1\n\t"
        ".else\n\tpexew %1, %3\n\t.endif\n\t" COMPONENT_OUTPUT("%1")
        : "=f,r,m,r"(value), "=r,r,r,r"(scratch), "=j,j,j,j"(lane) : "r,r,r,j"(q));
    return value;
}

// Blend two unit quaternions on the sphere.
extern "C" Quaternion func_00184210(Quaternion a, Quaternion b, float t, float turns);

// Rotate the first three rows about one coordinate axis.
extern "C" void func_00184488(Matrix *m, float angle);  // X
extern "C" void func_00184578(Matrix *m, float angle);  // Y
extern "C" void func_00184668(Matrix *m, float angle);  // Z

// Set the rotation about a unit axis.
extern "C" void func_00184748(Matrix *m, Vector axis, float angle);

// Rotate the first three rows about X, Y and Z in that order.
extern "C" void func_001848C8(Matrix *m, float x, float y, float z);

// Start at identity and rotate about X, Y and Z in that order.
extern "C" void func_00184920(Matrix *m, float x, float y, float z);

// Only the instruction order shows the assert.
inline void SetRotation(Matrix &m, Vector angles) {
    GAME_ASSERT();
    func_00184920(&m, GetX(angles.q), GetY(angles.q), GetZ(angles.q));
}

// Write just the rotation rows, leaving the last row to the caller.
extern "C" void func_001849A8(Matrix *m, float x, float y, float z);

// Each component comes from a separate out-of-line read of the packed angles.
inline void SetRotationRows(Matrix &m, Vector angles) {
    func_001849A8(&m, GetX(angles.func_00239268()), GetY(angles.func_00239270()),
                  GetZ(angles.func_00239278()));
}

// Return the packed vector for GetX. Defined here, it stays out of line.
inline Quadword Vector::func_00239268() const {
    return q;
}

// Return the packed vector for GetY.
inline Quadword Vector::func_00239270() const {
    return q;
}

// Return the packed vector for GetZ.
inline Quadword Vector::func_00239278() const {
    return q;
}

// Return the transpose of a matrix.
extern "C" Matrix func_00184ED0(const Matrix &m);

// Look from eye to target along minus z, rolled about z. If camera is not null, it
// gets the inverse of the view.
extern "C" void func_00184F40(Matrix *view, Vector eye, Vector target, Vector up, float roll,
                              Matrix *camera);

// Rebuild the axes from the first two rows, preserving the translation and the
// w component of every row. If the two are not perpendicular, the new y and z axes
// are shorter than 1.
extern "C" Matrix func_00185270(const Matrix &m);

// Invert a rotation with a translation. The axes must be perpendicular and of length 1.
extern "C" Matrix func_00185318(const Matrix &m);

// Invert any matrix whose fourth column is 0 0 0 1, shear included. The determinant
// is not tested for zero.
extern "C" Matrix func_001853D8(const Matrix &m);

// The packed w setters need zero without a preceding assert. With the
// assert two component stores in the quaternion constructor move earlier.
inline Quadword PackedZero() {
    Quadword zero;
    asm("vsub.xyzw %0, $vf0, $vf0" : "=j"(zero));
    return zero;
}

// Only the instruction order in func_00136870 shows the assert. The scale
// reaches its vector register first.
inline Quadword ZeroVector() {
    GAME_ASSERT();
    return PackedZero();
}

// Move a float to the x component. The other three hold leftovers that nothing
// reads. As in PackFloats, a constant goes straight into the scratch
// register. The variable case in func_00136870 needs the scratch too.
inline Quadword PackX(float value) {
    Quadword q, scratch;
    asm(".if %A1\n\t"
        "li.s %1, %2\n\t"
        "qmtc2 %1, %0\n\t"
        ".else\n\t"
        "qmtc2 %2, %0\n\t"
        ".endif"
        : "=j,j"(q), "=r,r"(scratch) : "r,F"(value));
    return q;
}

// PackX with the value in the scratch register itself. func_00184488,
// func_00184578 and func_00184668 need it for the cosine. In func_00184748 the
// compiler stops at this form with an impossible reload.
inline Quadword PackXInPlace(float value) {
    Quadword q, scratch;
    asm(".if %A1\n\t"
        "li.s %1, %2\n\t"
        "qmtc2 %1, %0\n\t"
        ".else\n\t"
        "qmtc2 %2, %0\n\t"
        ".endif"
        : "=j,j"(q), "=r,r"(scratch) : "1,F"(value));
    return q;
}

// Only the order in RandomVector shows the assert. Both copies of the
// constants are stored before x is broadcast.
inline Vector BroadcastX(Quadword v) {
    Vector result;
    Quadword zero = PackedZero();
    GAME_ASSERT();
    asm("vaddx.xyzw %0, %1, %2x" : "=j"(result.q) : "j"(zero), "j"(v));
    return result;
}

// Add the x component of b to the x component of a.
inline Quadword AddToX(Quadword a, Quadword b) {
    asm("vaddx.x %0, %0, %2x" : "=j"(a) : "0"(a), "j"(b));
    return a;
}

// Add the x component of b to the y component of a. Only the instruction order
// in func_00136870 shows the assert here and in AddToZ. Each row is stored
// before the next is computed.
inline Quadword AddToY(Quadword a, Quadword b) {
    GAME_ASSERT();
    asm("vaddx.y %0, %0, %2x" : "=j"(a) : "0"(a), "j"(b));
    return a;
}

// Add the x component of b to the z component of a.
inline Quadword AddToZ(Quadword a, Quadword b) {
    GAME_ASSERT();
    asm("vaddx.z %0, %0, %2x" : "=j"(a) : "0"(a), "j"(b));
    return a;
}

// Sum the first three components in x.
inline Quadword SumXYZ(Quadword v) {
    Quadword sum;
    asm("vaddy.x %0, %1, %1y" : "=j"(sum) : "j"(v));
    asm("vaddz.x %0, %0, %2z" : "=j"(sum) : "0"(sum), "j"(v));
    return sum;
}

// The sum of the squares of x, y and z, in the x component.
inline Quadword SquaredLength(Quadword v) {
    return SumXYZ(Multiply(v, v));
}

// The dot product of x, y and z as a float. Only the instruction order in
// func_001383A8 shows the assert. The sum finishes before the scale is loaded.
inline float Dot(Quadword a, Quadword b) {
    Quadword product = Multiply(a, b);
    GAME_ASSERT();
    return GetX(SumXYZ(product));
}

// The FPU's square root. The compiler's own versions of it call the library.
inline float SquareRoot(float value) {
    float root;
    asm("sqrt.s %0, %1" : "=f"(root) : "f"(value));
    return root;
}

// The length of x, y and z. Only the instruction order in func_00136870 shows
// the assert. The registers are saved before the vector is loaded.
inline float Length(const Vector &v) {
    GAME_ASSERT();
    return SquareRoot(GetX(SquaredLength(v.q)));
}

// The cross product of a and b, with w cleared. Only the instruction order in
// func_00136870 shows the assert. The next row is loaded after the product.
inline Quadword Cross(const Vector &a, const Vector &b) {
    register int acc asm("accum");
    Quadword product;
    asm("vopmula.xyz ACC, %1, %2" : "=a"(acc) : "j"(a.q), "j"(b.q));
    asm("vopmsub.xyz %0, %1, %2" : "=j"(product) : "j"(b.q), "j"(a.q), "a"(acc));
    asm("vsub.w %0, %0, %0" : "=j"(product) : "0"(product));
    GAME_ASSERT();
    return product;
}

// Multiply all four components by the x component of the scale.
inline Quadword ScaleVector(Quadword v, Quadword scale) {
    Quadword product;
    asm("vmulx.xyzw %0, %1, %2x" : "=j"(product) : "j"(v), "j"(scale));
    return product;
}

// Scale a row by reference. The copy that ScaleRow passes stays on the stack
// only with the assert, and it pads the join at 0013D218 in func_0013CFF0.
inline Quadword MultiplyRowX(const Vector &row, Quadword scale) {
    GAME_ASSERT();
    return ScaleVector(row.q, scale);
}

// Scale a copy of a row.
inline Quadword ScaleRow(Vector row, Quadword scale) {
    return MultiplyRowX(row, scale);
}

// Subtract all four components.
inline Quadword Subtract(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsub.xyzw %0, %1, %2" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Add all four components.
inline Quadword Add(Quadword a, Quadword b) {
    Quadword sum;
    asm("vadd.xyzw %0, %1, %2" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

// Read the w component through the x component of a VU0 register. Slot 10 of the
// ball hull only stores a ball's radius, and even that passes through the FPU.
inline float GetW(Quadword q) {
    Quadword x, component;
    float value;
    asm("vaddw.x %0, $vf0, %1w" : "=j"(x) : "j"(q));
    asm("qmfc2 %0, %1" : "=r"(component) : "j"(x));
    asm("mtc1 %1, %0" : "=f"(value) : "r"(component));
    return value;
}

// Set w to 1, keeping x, y and z.
inline Quadword WithUnitW(Quadword q) {
    asm("vmove.w %0, $vf0" : "=j"(q) : "0"(q));
    return q;
}

// Multiply w by the x component of the scale, keeping x, y and z.
inline Quadword ScaleW(Quadword q, Quadword scale) {
    asm("vmulx.w %0, %0, %2x" : "=j"(q) : "0"(q), "j"(scale));
    return q;
}

// Replace w with the w of the source, keeping x, y and z.
inline Quadword CopyW(Quadword dest, Quadword source) {
    asm("vmove.w %0, %2" : "=j"(dest) : "0"(dest), "j"(source));
    return dest;
}

// Replace w, keeping x, y and z. Only the instruction order in func_001383A8
// shows the assert. The updated point is stored before setting the result.
inline void SetW(Vector &v, float value) {
    Quadword zero = ZeroVector();
    Quadword w = PackX(value);
    Quadword q = v.q;
    GAME_ASSERT();
    asm("vaddx.w %0, %2, %3x" : "=j"(q) : "0"(q), "j"(zero), "j"(w));
    v.q = q;
}

// Scale a vector to length 1 and return the length it had.
inline float Normalize(Vector &v) {
    float length = SquareRoot(Dot(v.q, v.q));
    v.q = MultiplyRowX(v, PackX(1.0f / length));
    return length;
}

// The last row is read after accumulating the first three. The assert
// aligns the type 1 path after the angle calculation in the emitter update.
inline Quadword Transform(const Matrix &m, Quadword point) {
    Quadword result;
    int acc = AccumulateRows(m.x.q, m.y.q, m.z.q, point);
    asm("vmaddw.xyzw %0, %1, %2w" : "=j"(result) : "j"(m.w.q), "j"(point), "a"(acc));
    GAME_ASSERT();
    return result;
}

// Take the absolute value of all four components in VU0.
inline Quadword AbsoluteVector(Quadword v) {
    Quadword result;
    asm("vabs.xyzw %0, %1" : "=j"(result) : "j"(v));
    return result;
}

// Only the order in func_00184210 places the assert here. The negated
// quaternion is stored before the dot product changes sign.
inline void Negate(Vector &v) {
    v.q = Subtract(ZeroVector(), v.q);
    GAME_ASSERT();
}

// Zero minus a vector. Only the order in func_00184F40 and func_00185318 shows the
// assert. The zero is ready before the vector is loaded.
inline Quadword Negated(const Vector &v) {
    Quadword zero = PackedZero();
    GAME_ASSERT();
    return Subtract(zero, v.q);
}

// Negate x by subtracting it from zero in VU0.
inline Quadword NegativeX(Quadword v) {
    Quadword result;
    asm("vsubx.x %0, $vf0, %1x" : "=j"(result) : "j"(v));
    return result;
}

// Put zero minus y, z or w in x. The other components are unused.
inline Quadword NegativeY(Quadword v) {
    Quadword result;
    asm("vsuby.x %0, $vf0, %1y" : "=j"(result) : "j"(v));
    return result;
}

inline Quadword NegativeZ(Quadword v) {
    Quadword result;
    asm("vsubz.x %0, $vf0, %1z" : "=j"(result) : "j"(v));
    return result;
}

inline Quadword NegativeW(Quadword v) {
    Quadword result;
    asm("vsubw.x %0, $vf0, %1w" : "=j"(result) : "j"(v));
    return result;
}

// Subtract z from x. Only the order in the emitter update shows the assert.
// The normalized vector is stored before the subtraction.
inline Quadword SubtractZ(Quadword x, Quadword v) {
    GAME_ASSERT();
    asm("vsubz.x %0, %0, %2z" : "=j"(x) : "0"(x), "j"(v));
    return x;
}

// Multiply x by the scale's x component, leaving the other lanes alone.
inline Quadword ScaleX(Quadword x, Quadword scale) {
    asm("vmulx.x %0, %0, %2x" : "=j"(x) : "0"(x), "j"(scale));
    return x;
}

// Normalize xyz in a copy, preserving w. The padded exit of func_0013CFF0 shows the
// assert, and so does the instruction order elsewhere. The emitter update converts
// the angle before the squares are summed, and the ball hull's segment test stores
// the raw plane first.
inline Vector NormalizeDirection(Vector result) {
    Quadword squared = Multiply(result.q, result.q);
    GAME_ASSERT();
    Quadword length = SumXYZ(squared);
    asm("vrsqrt Q, $vf0w, %2x\n\tvwaitq\n\tvmulq.xyz %0, %0, Q\n\tvnop\n\tvnop"
        : "=j"(result.q) : "0"(result.q), "j"(length));
    return result;
}

// Scale all four components by the w component of the second vector.
inline Quadword ScaleVectorW(Quadword v, Quadword scale) {
    Quadword product;
    asm("vmulw.xyzw %0, %1, %2w" : "=j"(product) : "j"(v), "j"(scale));
    return product;
}

// Add the two w components to get the sum of two radii.
inline Quadword AddW(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddw.w %0, %1, %2w" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

// Subtract the two w components, a ball's radius from a plane's offset.
inline Quadword SubtractW(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubw.w %0, %1, %2w" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Multiply only the w components, used for the squared radius.
inline Quadword MultiplyW(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulw.w %0, %1, %2w" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just x by the second vector's w.
inline Quadword MultiplyXByW(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulw.x %0, %1, %2w" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just y by the second vector's w.
inline Quadword MultiplyYByW(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulw.y %0, %1, %2w" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just z by the second vector's w.
inline Quadword MultiplyZByW(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulw.z %0, %1, %2w" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just x by the second vector's x. Only the order in func_00142E00 shows the
// asserts in the products of y, z and w. It stores each component before the next
// multiply. The assert here is a guess that the function's registers need.
inline Quadword MultiplyXByX(Quadword a, Quadword b) {
    GAME_ASSERT();
    Quadword product;
    asm("vmulx.x %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just y by the second vector's x.
inline Quadword MultiplyYByX(Quadword a, Quadword b) {
    GAME_ASSERT();
    Quadword product;
    asm("vmulx.y %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just z by the second vector's x.
inline Quadword MultiplyZByX(Quadword a, Quadword b) {
    GAME_ASSERT();
    Quadword product;
    asm("vmulx.z %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Multiply just w by the second vector's x.
inline Quadword MultiplyWByX(Quadword a, Quadword b) {
    GAME_ASSERT();
    Quadword product;
    asm("vmulx.w %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Each square or product fills only the lane of its first factor.
inline Quadword SquareX(Quadword v) {
    Quadword square;
    asm("vmulx.x %0, %1, %1x" : "=j"(square) : "j"(v));
    return square;
}

inline Quadword SquareY(Quadword v) {
    Quadword square;
    asm("vmuly.y %0, %1, %1y" : "=j"(square) : "j"(v));
    return square;
}

inline Quadword SquareZ(Quadword v) {
    Quadword square;
    asm("vmulz.z %0, %1, %1z" : "=j"(square) : "j"(v));
    return square;
}

// The first three have no assert, unlike MultiplyXByX, MultiplyYByX and MultiplyZByX.
// The stores in func_001853D8 stay together only without it.
inline Quadword PackedMultiplyXByX(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulx.x %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword PackedMultiplyYByX(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulx.y %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword PackedMultiplyZByX(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulx.z %0, %1, %2x" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyYByY(Quadword a, Quadword b) {
    Quadword product;
    asm("vmuly.y %0, %1, %2y" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyZByY(Quadword a, Quadword b) {
    Quadword product;
    asm("vmuly.z %0, %1, %2y" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyZByZ(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulz.z %0, %1, %2z" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyXByY(Quadword a, Quadword b) {
    Quadword product;
    asm("vmuly.x %0, %1, %2y" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyXByZ(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulz.x %0, %1, %2z" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

inline Quadword MultiplyYByZ(Quadword a, Quadword b) {
    Quadword product;
    asm("vmulz.y %0, %1, %2z" : "=j"(product) : "j"(a), "j"(b));
    return product;
}

// Subtract the two x components in x.
inline Quadword SubtractXFromX(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubx.x %0, %1, %2x" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Subtract the two y components in y.
inline Quadword SubtractYFromY(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsuby.y %0, %1, %2y" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Subtract the two z components in z.
inline Quadword SubtractZFromZ(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubz.z %0, %1, %2z" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Add the x component of b to the w component of a.
inline Quadword AddXToW(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddx.w %0, %1, %2x" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

// Subtract a distance in x from the radius in w.
inline Quadword SubtractXFromW(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubx.w %0, %1, %2x" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Subtract the w component of b from the x component of a.
inline Quadword SubtractWFromX(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubw.x %0, %1, %2w" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Sum the products in pairs, x with y and w with z. The result is in x.
inline Quadword PackedDot4(Quadword a, Quadword b) {
    Quadword product = Multiply(a, b);
    Vector xy, zw;
    // The xy sum precedes the zw sum in the plane loop.
    GAME_ASSERT();
    asm("vaddy.x %0, %1, %1y" : "=j"(xy.q) : "j"(product));
    asm("vaddz.w %0, %1, %1z" : "=j"(zw.q) : "j"(product));
    Quadword sum;
    asm("vaddw.x %0, %1, %2w" : "=j"(sum) : "j"(xy.q), "j"(zw.q));
    return sum;
}

// The same dot product as a float.
inline float Dot4(Quadword a, Quadword b) {
    return GetX(PackedDot4(a, b));
}

// Clear the fourth component of a direction.
inline Quadword ClearW(Quadword q) {
    asm("vsub.w %0, %0, %0" : "=j"(q) : "0"(q));
    return q;
}

// Subtract x, y and z, leaving w of the destination alone.
inline void SubtractXYZ(Quadword &dest, Quadword a, Quadword b) {
    asm("vsub.xyz %0, %1, %2" : "+j"(dest) : "j"(a), "j"(b));
}

// Add the two w components, leaving x, y and z of the destination alone.
inline void AddRadii(Quadword &dest, Quadword a, Quadword b) {
    asm("vadd.w %0, %1, %2" : "+j"(dest) : "j"(a), "j"(b));
}

// All four components are one.
inline Quadword Ones() {
    Quadword ones;
    asm("vmaxw.xyzw %0, $vf0, $vf0w" : "=j"(ones));
    return ones;
}

// x squared plus y squared plus z squared minus w squared, in the x component.
inline Quadword SquaredGap(Quadword v) {
    register int acc asm("accum");
    Quadword squares = Multiply(v, v);
    // The padded joins in all three sphere searches show an assert.
    // Only the order puts it here. The squares come before the ones.
    GAME_ASSERT();
    Quadword ones = Ones();
    Quadword gap;
    asm("vadday.x ACC, %1, %1y" : "=a"(acc) : "j"(squares));
    asm("vmaddaz.x ACC, %1, %2z" : "=a"(acc) : "j"(ones), "j"(squares), "0"(acc));
    asm("vmsubw.x %0, %1, %2w" : "=j"(gap) : "j"(ones), "j"(squares), "a"(acc));
    return gap;
}

// The bits of x as an integer, for a test of the sign.
inline int GetXBits(Quadword q) {
    int bits;
    asm("qmfc2 %0, %1" : "=r"(bits) : "j"(q));
    return bits;
}

// Compare all four words. The compare and the packing of its four masks are two
// statements. As one statement they change the registers of Slot6 of the ball
// hull (0x00139C28).
inline int EqualWords(Quadword a, Quadword b) {
    Quadword equal;
    unsigned long mask;
    asm("pceqw %0, %1, %2" : "=r"(equal) : "r"(a), "r"(b));
    asm("ppach %0, $0, %1" : "=r"(mask) : "r"(equal));
    return mask == ~0UL;
}

// The following sums and differences produce just the named destination
// component. The other three lanes are unused.
inline Quadword AddYToX(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddy.x %0, %1, %2y" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword AddZToX(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddz.x %0, %1, %2z" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword AddXToY(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddx.y %0, %1, %2x" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword AddZToY(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddz.y %0, %1, %2z" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword AddXToZ(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddx.z %0, %1, %2x" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword AddYToZ(Quadword a, Quadword b) {
    Quadword sum;
    asm("vaddy.z %0, %1, %2y" : "=j"(sum) : "j"(a), "j"(b));
    return sum;
}

inline Quadword SubtractYFromZ(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsuby.z %0, %1, %2y" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

inline Quadword SubtractZFromX(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubz.x %0, %1, %2z" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

inline Quadword SubtractXFromY(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubx.y %0, %1, %2x" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

inline Quadword SubtractZFromY(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubz.y %0, %1, %2z" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

inline Quadword SubtractYFromX(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsuby.x %0, %1, %2y" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

inline Quadword SubtractXFromZ(Quadword a, Quadword b) {
    Quadword difference;
    asm("vsubx.z %0, %1, %2x" : "=j"(difference) : "j"(a), "j"(b));
    return difference;
}

// Only the order in the quaternion constructor shows the assert. The
// addition follows the packed constant and precedes the first result load.
// Unlike AddToX, the sum can take the place of the second operand.
inline Quadword AddScalarToX(Quadword v, float value) {
    Quadword x = PackX(value);
    GAME_ASSERT();
    Quadword sum;
    asm("vaddx.x %0, %1, %2x" : "=j"(sum) : "j"(v), "j"(x));
    return sum;
}

// Take the square root of y in VU0 and read the result through x.
inline float SquareRootY(Quadword v) {
    Quadword root;
    asm("vsqrt Q, %1y\n\tvwaitq\n\tvaddq.x %0, $vf0, Q\n\tvnop\n\tvnop"
        : "=j"(root) : "j"(v));
    return GetX(root);
}

// Take the square root of z in VU0 and read the result through x.
inline float SquareRootZ(Quadword v) {
    Quadword root;
    asm("vsqrt Q, %1z\n\tvwaitq\n\tvaddq.x %0, $vf0, Q\n\tvnop\n\tvnop"
        : "=j"(root) : "j"(v));
    return GetX(root);
}

// Copy one component through VU0, preserving the other three.
inline void SetXFromX(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddx.x %0, $vf0, %2x" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetXFromZ(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddz.x %0, $vf0, %2z" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetYFromX(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddx.y %0, $vf0, %2x" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetYFromY(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddy.y %0, $vf0, %2y" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetZFromX(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddx.z %0, $vf0, %2x" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetZFromY(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddy.z %0, $vf0, %2y" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

inline void SetZFromZ(Vector &v, Quadword value) {
    Quadword q = v.q;
    asm("vaddz.z %0, $vf0, %2z" : "=j"(q) : "0"(q), "j"(value));
    v.q = q;
}

// The constant vector has a one in w, so these three setters need a
// separate zero vector. Only the order in the quaternion constructor puts
// the asserts here. The earlier components are stored before w is set.
inline void SetWFromX(Vector &v, Quadword value) {
    Quadword zero = PackedZero();
    Quadword q = v.q;
    GAME_ASSERT();
    asm("vaddx.w %0, %2, %3x" : "=j"(q) : "0"(q), "j"(zero), "j"(value));
    v.q = q;
}

inline void SetWFromY(Vector &v, Quadword value) {
    Quadword zero = PackedZero();
    Quadword q = v.q;
    GAME_ASSERT();
    asm("vaddy.w %0, %2, %3y" : "=j"(q) : "0"(q), "j"(zero), "j"(value));
    v.q = q;
}

inline void SetWFromZ(Vector &v, Quadword value) {
    Quadword zero = PackedZero();
    Quadword q = v.q;
    GAME_ASSERT();
    asm("vaddz.w %0, %2, %3z" : "=j"(q) : "0"(q), "j"(zero), "j"(value));
    v.q = q;
}

// The padded joins of the quaternion constructor show asserts. Only the
// instruction order places these three after packing the scalar.
inline void SetX(Vector &v, float value) {
    Quadword scalar = PackX(value);
    GAME_ASSERT();
    SetXFromX(v, scalar);
}

inline void SetY(Vector &v, float value) {
    Quadword scalar = PackX(value);
    GAME_ASSERT();
    SetYFromX(v, scalar);
}

inline void SetZ(Vector &v, float value) {
    Quadword scalar = PackX(value);
    GAME_ASSERT();
    SetZFromX(v, scalar);
}

#endif
