struct Shape {
    int sides;
    Shape();
    virtual ~Shape() {}
    virtual int Area() = 0;
    virtual int Sides() { return sides; }
};

struct Label {
    int tag;
    virtual int Tag();
};

struct Square : Shape, Label {
    int width;
    Square();
    virtual int Area();
    virtual int Width();
    virtual int Tag();
};

// PARTIAL makes the compiler write out a constructor that nothing calls. The
// full build stands for the game, whose linker removed it.
struct Stamp {
    int ink;
#ifdef PARTIAL
    Stamp() { ink = 2; }
#else
    Stamp();
#endif
    virtual int Ink();
};

extern "C" int __pure_virtual() { return 0; }
extern "C" void __builtin_delete(void *) {}

#ifndef PARTIAL
Shape::Shape() {
    sides = 0;
}

int Label::Tag() {
    return tag;
}
#endif

Square::Square() {
    width = 1;
}

int Square::Area() {
    return width * width;
}

#ifndef PARTIAL
int Square::Width() {
    return width;
}
#endif

int Square::Tag() {
    return width;
}

int Stamp::Ink() {
    return ink;
}
