"""Small C++ fixtures exercise both sides of the repository rules."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_decls
import check_layout
import check_sources
from cxx_scan import File, scan

UNIT = "src/unit.cpp"
HEADER = "include/game/object.h"
BODY = "void Object::run() {}"
REASON = "// Different register allocation\n"


def sources(text, *entries):
    return check_sources.check([File(UNIT, text)], list(entries))


def decls(text, headers=None):
    return check_decls.check([File(UNIT, text)] + [File(p, s) for p, s in (headers or {}).items()])


class Scanner(unittest.TestCase):
    def test_mask_and_boundaries(self):
        text = r'''/* register
        } */
        namespace Outer {
        extern "C" {
        void go() { if (true) { char c = '\''; const char *s = "a\"asm}"; } }
        }
        struct T {
            struct Nested { int internal; };
            int a[2]; // 0x0
            void f() { int local; }
        };
        enum E { one, two };
        union U { int count; };
        extern int total;
        }'''
        file = File(HEADER, text)
        self.assertEqual(len(text), len(file.masked))
        self.assertEqual(file.masked.index("go"), text.index("go"))
        self.assertEqual(file.masked.count("\n"), text.count("\n"))
        self.assertNotRegex(file.masked, "register|asm")
        self.assertEqual([f.name for f in file.functions], ["Outer::go", "Outer::T::f"])
        self.assertEqual([t.name for t in file.types], ["Outer::T", "Outer::E", "Outer::U"])
        self.assertEqual([(m.name, m.line, m.comment) for m in file.types[0].members],
                         [("a", 9, "// 0x0")])
        self.assertEqual(file.decls[0].external, "Outer::total")

    def test_cannot_scan(self):
        for code in ("template<class T> void f() {}", "void f() {", "}", "void f(] {}",
                     'void f() { "bad; }', "/*", "DEFINE(f) {}", "DEFINE(f);",
                     "#define MAKE(f) int f() {}", "struct T { int x, y; };",
                     "Vector<int> items;", "#define FAST regis\\\nter",
                     "int a[] = {1, 2}", "#define CAT(x, y) x ## y"):
            with self.subTest(code=code), self.assertRaisesRegex(ValueError, "unit.cpp:2:"):
                File(UNIT, "\n" + code)

    def test_macro_that_is_one_statement(self):
        for body in ("do {} while (0)", "do { (x); } \\\n while ( 0 )"):
            with self.subTest(body=body):
                file = File(UNIT, f"#define CHECK(x) {body}\nvoid f() {{ CHECK(1); }}")
                self.assertEqual([f.name for f in file.functions], ["f"])
        for body in ("do {} while (0) {", "do {} while (1)", "do { { } } while (0)",
                     "{}", "struct T { int x; }", "do {} while (0); struct T {}"):
            with self.subTest(body=body), self.assertRaisesRegex(ValueError, "unit.cpp:1:"):
                File(UNIT, f"#define CHECK(x) {body}\nvoid f() {{}}")
        # What the statement holds still counts.
        self.assertIn("asm needs", " ".join(sources('#define CHECK() do { asm(""); } while (0)')))

    def test_macro_in_definition(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / HEADER).parent.mkdir(parents=True)
            (root / UNIT).parent.mkdir()
            (root / HEADER).write_text("#define NAME() real()")
            (root / UNIT).write_text('#include "game/object.h"\nvoid NAME() {}')
            with self.assertRaisesRegex(ValueError, "unit.cpp:2: macro"):
                scan(root)
            (root / UNIT).write_text('#include "game/object.h"\nvoid real() {}')
            self.assertEqual(len(scan(root)), 2)


class Near(unittest.TestCase):
    def test_branch_selection(self):
        for guard in ("ifdef NONMATCHING", "if defined NONMATCHING", "if defined(NONMATCHING)",
                      "if OTHER && (defined ( NONMATCHING ) || defined NONMATCHING)",
                      "if OTHER\n#elif defined(NONMATCHING)",
                      "ifndef NONMATCHING\nvoid other() {}\n#else",
                      "if ! defined NONMATCHING\nvoid other() {}\n#else",
                      "if A\n#elif !defined(NONMATCHING)\n#else",
                      "if defined(OTHER) && \\\n defined(NONMATCHING)"):
            with self.subTest(guard=guard):
                prefix = f"#{guard}\n"
                suffix = BODY + "\n#endif\n"
                self.assertEqual(sources(prefix + REASON + suffix), [])
                self.assertIn("Object::run", " ".join(sources(prefix + suffix)))

    def test_body_and_nested_guards(self):
        code = "void f() {\n#ifdef NONMATCHING\n#if A\nreturn;\n#endif\n#endif\n}"
        self.assertEqual(sources("/* ee-GCC\n   chose another slot */\n" + code), [])
        self.assertIn("near-miss", " ".join(sources(code)))
        self.assertEqual(sources("#ifndef NONMATCHING\n" + BODY + "\n#endif\n" + BODY), [])
        self.assertEqual(sources("#ifdef NONMATCHING\n" + REASON + BODY +
                                 "\n#else\nvoid other() {}\n#endif"), [])

    def test_directly_above(self):
        for comment in ("// Compiler", "/* ORIGINAL */", "// differs\n// in size", "// ee-gcc"):
            self.assertEqual(sources(f"#ifdef NONMATCHING\n{comment}\n{BODY}\n#endif"), [])
        for comment in ("// TODO", "// differs\n", "int a; // compiler", "// undifferentiated"):
            with self.subTest(comment=comment):
                self.assertIn("near-miss", " ".join(sources(f"#ifdef NONMATCHING\n{comment}\n{BODY}\n#endif")))

    def test_invalid_tests_and_directives(self):
        for directive in ("define NONMATCHING 1", "undef NONMATCHING", "define X NONMATCHING",
                          "else", "endif", "ifdef A"):
            with self.subTest(directive=directive), self.assertRaisesRegex(ValueError, "unit.cpp:1:"):
                sources("#" + directive + "\n" + REASON + BODY)
        for condition in ("if NONMATCHING", "if ! ( defined NONMATCHING || A )",
                          "if defined(NONMATCHING) == 0", "if (defined NONMATCHING) == 0",
                          "if defined NONMATCHING && !defined(NONMATCHING)",
                          "ifdef NONMATCHING || A", "if (defined NONMATCHING"):
            with self.subTest(condition=condition), self.assertRaisesRegex(ValueError, "unit.cpp:1:"):
                sources("#" + condition + "\n" + REASON + BODY + "\n#endif")


class Assembly(unittest.TestCase):
    entry = dict(file=UNIT, function="Object::run", uses=["asm"], why="EE instruction")
    scope = dict(file=UNIT, scope="file", uses=["asm"], why="assembly includes")

    def test_tokens_and_scopes(self):
        self.assertEqual(sources('INCLUDE_ASM("folder", name);\n// register\n'
                                 'void f() { const char *s = "asm"; int registered; }'), [])
        for token in ("asm", "__asm", "__asm__"):
            with self.subTest(token=token):
                code = f'void Object::run() {{ {token}("instruction"); }}'
                self.assertEqual(sources(code, self.entry), [])
                self.assertIn("needs", " ".join(sources(code, self.scope)))
                self.assertIn("needs", " ".join(sources(code)))
        both = dict(self.entry, uses=["asm", "register"])
        code = 'void Object::run() { register int x; asm(""); }'
        self.assertEqual(sources(code, both), [])
        self.assertIn("register needs", " ".join(sources(code, self.entry)))

    def test_macro_and_stale_entries(self):
        macro = '#define OP(x) \\\n __asm__(x)'
        self.assertEqual(sources(macro, self.scope), [])
        self.assertIn("file scope: asm needs", " ".join(sources(macro, self.entry)))
        self.assertIn("register needs", " ".join(sources("#define FAST register")))
        for row in (self.scope, self.entry, dict(self.entry, file="src/gone.cpp"),
                    dict(self.entry, function="gone")):
            with self.subTest(row=row):
                self.assertIn("unused", " ".join(sources(BODY, row)))

    def test_invalid_permissions(self):
        for field in self.entry:
            for change in ({field: ""}, {field: None}):
                with self.subTest(change=change), self.assertRaisesRegex(ValueError, "entry"):
                    sources("", dict(self.entry, **change))
            row = self.entry.copy()
            del row[field]
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "entry"):
                sources("", row)
        for change in (dict(uses=[]), dict(uses=["other"]), dict(why="  "), dict(scope="file")):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "entry"):
                sources("", dict(self.entry, **change))
        with self.assertRaisesRegex(ValueError, "duplicate"):
            sources("", self.entry, self.entry)


class Declarations(unittest.TestCase):
    def test_type_definitions(self):
        for kind in ("struct", "class", "union", "enum"):
            with self.subTest(kind=kind):
                body = "one" if kind == "enum" else "int x;"
                definition = f"{kind} A {{ {body} }};"
                self.assertEqual(decls(definition, {HEADER: '// A\nconst char *s = "A";'}), [])
                self.assertIn("already defined", " ".join(decls(definition, {HEADER: f"{kind} A {{}};"})))
                self.assertIn("named in", " ".join(decls(definition, {"src/b.cpp": "A *a;"})))
                self.assertIn("named in", " ".join(decls(definition, {HEADER: "A *a;"})))

    def test_unknown_and_padding(self):
        for name in ("unk", "pad", "m_pad", "_padC", "m_unk0", "_unk", "unk0xC", "pad1a", "unknown"):
            with self.subTest(name=name):
                errors = decls("", {HEADER: f"class A {{ private: int {name}; }};"})
                self.assertIn("upper-case", " ".join(errors))
        for member in ("char pad0[4];", "int unk4C;", "int count; // 0x0"):
            with self.subTest(member=member):
                definition = "struct A {\n" + member + "\n};"
                self.assertEqual(decls("", {HEADER: definition}), [])
                self.assertIn("move the type", " ".join(decls(definition)))

    def test_forwards(self):
        self.assertEqual(decls("void f(int); void f(int a) {}"), [])
        self.assertEqual(decls('extern "C" void f(void); void f() {}'), [])
        self.assertIn("declare f", " ".join(decls("void f(int); void f(float a) {}")))
        for statement in ('extern "C" void f(void);', 'extern "C" { void f(void); }',
                          "extern int x[2];", "int f(int x);", 'extern "C" int count;'):
            with self.subTest(statement=statement):
                self.assertEqual(decls("", {HEADER: statement}), [])
                self.assertIn("declare", " ".join(decls(statement)))
                self.assertIn("already declared", " ".join(decls("", {
                    HEADER: statement, "include/game/other.h": statement})))

    def test_include_graph(self):
        for definition, declaration in [
                (BODY, "struct Object { void run(); };"),
                ("int f(int x) { return x; }", "int f(int);"),
                ("void f(int n) {}", "void f(int count = 1);"),
                ("void f(int values[]) {}", "void f(int data[]);"),
                ("void f(void (*run)()) {}", "void f(void (*callback)());"),
                ("void module::f() {}", "namespace module { void f(); }")]:
            with self.subTest(definition=definition):
                headers = {HEADER: declaration, "include/game/all.h": '#include "object.h"'}
                self.assertEqual(decls('#include "game/all.h"\n' + definition, headers), [])
                self.assertEqual(decls('#include "game/object.h"\n' + definition, headers), [])
                self.assertIn("must include", " ".join(decls(definition, headers)))
        self.assertIn("no SDK or system", " ".join(decls("#include <math.h>")))
        self.assertIn("no SDK or system", " ".join(decls("", {HEADER: "#include <x>"})))
        self.assertIn("cannot find", " ".join(decls('#include "unknown.h"')))
        self.assertIn("expected", " ".join(decls("#include MACRO")))


class Layout(unittest.TestCase):
    code = """namespace M {
class A {
    int pad0;
protected:
    int unk4; // 0x4
    int count; // 0x8 bytes
    int other; // size 0x10
};
}"""
    assembly = "layout_offset_2:\n .word 8\nlayout_offset_0:\n .word 0\nlayout_offset_1:\n .word 4\n"

    def test_probes(self):
        files = [File(HEADER, self.code), File(UNIT, BODY)]
        fields = list(check_layout.probes(files))
        self.assertEqual(len(fields), 3)
        self.assertEqual(fields[1].expected, {"name": 4, "comment": 4})
        text = check_layout.translation_unit(files, fields)
        self.assertIn('#include "game/object.h"', text)
        self.assertNotIn(UNIT, text)
        self.assertIn("int layout_offset_2 = (int)&((M::A *)0)->count;", text)
        self.assertEqual(check_layout.compare(fields, self.assembly), [])
        with self.assertRaisesRegex(ValueError, "move the type"):
            list(check_layout.probes([File(UNIT, self.code)]))

    def test_wrong_offsets(self):
        fields = list(check_layout.probes([File(HEADER, self.code)]))
        problems = check_layout.compare(fields, self.assembly.replace(".word 4", ".word 12"))
        self.assertEqual(problems, [f"{HEADER}:5: M::A::unk4 is at 0xC, its {source} says 0x4"
                                    for source in ("name", "comment")])
        self.assertIn("missing", " ".join(check_layout.compare(fields, "")))

    def test_comment_on_last_member_only(self):
        fields = list(check_layout.probes([File(HEADER, "struct T { int a; int b; // 0x4\n};")]))
        self.assertEqual([p.expression for p in fields], ["(int)&((T *)0)->b"])

    def test_unreadable_assembly(self):
        for assembly in (self.assembly * 2, self.assembly.replace(".word 0", ".word symbol")):
            with self.subTest(assembly=assembly), self.assertRaisesRegex(ValueError, "layout value"):
                check_layout.offsets(assembly)
