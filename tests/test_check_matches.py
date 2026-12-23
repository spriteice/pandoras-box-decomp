from contextlib import redirect_stdout
import hashlib
import io
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

from tests.elf_writer import TEXT, object_file, words

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_matches as cm
from hash_functions import Definition, Record

FIRST = ("first", 0, 8, 2, 1, TEXT)
SECOND = ("second", 8, 8, 2, 1, TEXT)
CODE = words(1, 2)
BASE = 64


def record(address):
    return Record(address, len(CODE), hashlib.sha256(CODE).hexdigest())


def unit(data=CODE, symbols=(FIRST,), rel=()):
    return cm.matches.Unit(cm.elf32.Elf(object_file(data, symbols, rel)), ())


class Diagnostics(unittest.TestCase):
    def test_exact_warning_used_or_unused(self):
        entries = [dict(file="src/sample.cpp", warning="issue", why="reason")]
        warnings = cm.Warnings(entries)
        self.assertTrue(warnings.unused())
        for line in ("src/other.cpp:1: warning: issue", "src/sample.cpp:1: warning: issue ",
                     "src/sample.cpp:1: error: issue", "note", "\n"):
            self.assertTrue(warnings.check(line))
        self.assertFalse(warnings.check("src\\sample.cpp:2:3: warning: issue\n"))
        self.assertFalse(warnings.check("src/sample.cpp:7: warning: issue"))
        self.assertFalse(warnings.unused())

    def test_duplicate_or_missing_reason(self):
        entry = dict(file="a", warning="b", why="reason")
        for rows in ([entry, entry], [dict(entry, why=" ")]):
            with self.assertRaises(ValueError):
                cm.Warnings(rows)


class Checks(unittest.TestCase):
    def setUp(self):
        self.records = {BASE: record(BASE), BASE + 8: record(BASE + 8)}
        self.symbols = {"first": Definition(BASE, True, 8), "second": Definition(BASE + 8, True, 8)}
        self.disc = cm.elf32.Elf(object_file(CODE * 2, address=BASE, executable=True))

    def test_only_extra_functions_are_near_and_must_differ(self):
        for data, expected in [(words(2, 1), 1), (CODE, 0)]:
            check = cm.Check(self.symbols, self.records)
            compiler = Mock()
            extra = unit(words(3, 4) + data, [FIRST, SECOND])
            compiler.compile.side_effect = [(unit(), True), (extra, False)]
            problems = check.unit("source", compiler)
            self.assertEqual(check.totals, cm.Totals(1, 1, expected, 8, 16))
            if expected:
                self.assertFalse(problems)
            else:
                self.assertIn("source: second: matches", problems[0])

    def test_disc_compares_build_bytes_and_relocations(self):
        external = ("other", 0, 0, 0, 1, 0)
        for build in (unit(words(2, 1)), unit(CODE, [FIRST, external], [(0, 2, 2)]), unit(b"", [])):
            check = cm.Check(self.symbols, self.records, self.disc)
            compiler = Mock()
            compiler.compile.side_effect = [(unit(), False), (build, False)]
            problems = check.unit("source", compiler)
            self.assertIn("source: first: bytes or relocations", problems[0])
            self.assertEqual(check.totals.matched, 0)

    def test_build_only_functions_must_have_assembly(self):
        check = cm.Check(self.symbols, self.records, self.disc)
        compiler = Mock()
        compiler.compile.side_effect = [(unit(), False), (unit(CODE * 2, [FIRST, SECOND]), False)]
        with patch.object(cm.hash_functions, "assembly", return_value=[]):
            self.assertIn("second: missing with SKIP_ASM", check.unit("source", compiler)[0])

    def test_near_compile_error_preserves_normal_problems(self):
        check = cm.Check(self.symbols, self.records)
        compiler = Mock()
        compiler.compile.side_effect = [(unit(words(0, 0)), True), ValueError("near compile failed")]
        problems = check.unit("source", compiler)
        self.assertIn("SHA-256", problems[0])
        self.assertIn("near compile failed", problems[1])

    def test_normal_mismatch_and_duplicate_claim(self):
        check = cm.Check(self.symbols, self.records)
        compiler = Mock()
        compiler.compile.return_value = unit(words(1, 3)), False
        self.assertIn("SHA-256", check.unit("source", compiler)[0])
        self.assertIn("already claimed", check.unit("copy", compiler)[0])

    def test_cli_reports_totals_and_failure(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "src/lib").mkdir(parents=True)
            (root / "src/lib/sample.cpp").touch()
            table = root / "table.md"
            self.enterContext(patch.object(cm, "ROOT", root))
            self.enterContext(patch.object(cm.hash_functions, "definitions", return_value=self.symbols))
            self.enterContext(patch.object(cm.hash_functions, "load_manifest", return_value=self.records))
            self.enterContext(patch.object(cm.hash_functions, "load_layout", return_value=(Mock(units={}), {})))
            self.enterContext(patch.object(cm.setup_toolchain, "load", return_value={}))
            compiler = self.enterContext(patch.object(cm, "Compiler")).return_value
            with redirect_stdout(io.StringIO()) as log:
                compiler.compile.return_value = unit(), False
                self.assertEqual(cm.main(["--markdown", str(table)]), 0)
                self.assertIn("| 1 | 1 | 0 | 8 / 16 | 0 / 0 | 0 |", table.read_text())
                compiler.compile.return_value = unit(words(0, 0)), False
                self.assertEqual(cm.main([]), 1)
                compiler.compile.return_value = unit(), False
                self.symbols["_vt$7Missing"] = cm.hash_functions.Definition(BASE, False)
                self.assertEqual(cm.main([]), 1)
            self.assertIn("src/lib/sample.cpp: first", log.getvalue())
            self.assertIn("_vt$7Missing: expected the vtable of a class", log.getvalue())

    def test_cli_status_written_checked_or_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "src").mkdir()
            (root / "src/sample.cpp").write_text(
                "// FAKEMATCH: unusual cast\n// FAKEMATCH: implausible order\nvoid f() {}\n")
            (root / "config").mkdir()
            (root / "config/regions.toml").write_text(f"[game]\nstart = {BASE}\nend = {BASE + 8}\n")
            (root / "docs").mkdir()
            status = root / "docs/status.md"
            status.write_text(f"head\n{cm.progress.BEGIN}\n{cm.progress.END}\ntail\n")
            self.enterContext(patch.object(cm, "ROOT", root))
            self.enterContext(patch.object(cm.hash_functions, "definitions", return_value=self.symbols))
            self.enterContext(patch.object(cm.hash_functions, "load_manifest", return_value=self.records))
            self.enterContext(patch.object(cm.hash_functions, "load_layout",
                                           return_value=(Mock(units={}, data=[]), {})))
            self.enterContext(patch.object(cm.setup_toolchain, "load", return_value={}))
            compiler = self.enterContext(patch.object(cm, "Compiler")).return_value
            with redirect_stdout(io.StringIO()) as log:
                compiler.compile.return_value = unit(), False
                self.assertEqual(cm.main(["--status", "check"]), 1)
                self.assertIn("out of date", log.getvalue())
                self.assertEqual(cm.main(["--status", "write"]), 0)
                text = status.read_text()
                self.assertTrue(text.startswith("head\n") and text.endswith("\ntail\n"))
                self.assertIn(f"| `game` | `{BASE:#010x}`-`{BASE + 8:#010x}` | 1 / 1 | 0 | 8 / 8 | 100.00% |",
                              text)
                self.assertIn(f"| {cm.progress.REST} |  | 0 / 1 | 0 | 0 / 8 | 0.00% |", text)
                self.assertEqual(cm.main(["--status", "check"]), 0)
                marker = "Functions marked `FAKEMATCH`: 1."
                self.assertIn(marker, text)
                status.write_text(text.replace(marker, "Functions marked `FAKEMATCH`: 0."))
                self.assertEqual(cm.main(["--status", "check"]), 1)
                self.assertEqual(cm.main(["--status", "write"]), 0)
                self.assertEqual(status.read_text(), text)
                # A failing check never writes the table.
                compiler.compile.return_value = unit(words(0, 0)), False
                self.assertEqual(cm.main(["--status", "write"]), 1)
                self.assertIn("progress table skipped", log.getvalue())
                self.assertEqual(status.read_text(), text)


class Compile(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(patch.object(cm, "ROOT", self.root))
        self.enterContext(patch.dict(os.environ, {}, clear=True))
        # The compiler runs through proc.run, which collects its output in files.
        self.run_driver = self.enterContext(patch.object(cm.proc, "run", side_effect=self.fake_driver))
        self.source = Path("src/unit.cpp")
        (self.root / "src").mkdir()
        (self.root / self.source).touch()
        (self.root / "header.h").write_text("#ifdef NONMATCHING")
        self.driver = self.root / "tool/driver"
        self.driver.parent.mkdir()
        self.driver.write_bytes(b"driver")
        pin = dict(path="driver", sha256=hashlib.sha256(b"driver").hexdigest())
        self.config = dict(compiler_dir=str(self.root),
                           game_compiler=dict(name="tool", files=[pin], flags="-flag -flag2", text_markers=[]))

    def fake_driver(self, args, **kwargs):
        self.assertEqual(kwargs["cwd"], self.root)
        self.assertEqual(args[-1], self.source.as_posix())
        path = self.root / args[args.index("-o") + 1]
        self.assertTrue(path.is_relative_to(self.root / "build/check"))
        path.write_bytes(object_file(CODE, [FIRST]))
        for arg in args:
            if arg.startswith("-Wp,-MD,"):
                (self.root / arg.split(",")[-1]).write_text("unit.o: src/unit.cpp \\\n header.h\n")
        return subprocess.CompletedProcess(args, 0, "")

    def test_flags_deps_and_wine_defaults(self):
        compiler = cm.Compiler(self.config, cm.Warnings([]))
        self.assertTrue(compiler.compile(self.source, "check")[1])
        args, kwargs = self.run_driver.call_args
        self.assertEqual(args[0][:7], ["wine", self.driver.as_posix(), "-c", "-flag", "-flag2",
                                      "-Iinclude", "-DSKIP_ASM"])
        self.assertEqual(kwargs["env"]["WINEDEBUG"], "-all")
        self.assertEqual(kwargs["env"]["WINEPREFIX"], "/opt/wineprefix")
        compiler.compile(self.source, "near")
        self.assertIn("-DNONMATCHING", self.run_driver.call_args.args[0])
        compiler.compile(self.source, "build")
        self.assertNotIn("-DSKIP_ASM", self.run_driver.call_args.args[0])

    def test_assembly_uses_game_flags_and_warning_policy(self):
        compiler = cm.Compiler(self.config, cm.Warnings([]))
        with self.assertRaisesRegex(ValueError, "build/check"):
            compiler.assembly(self.source)
        self.source = Path("build/check/layout.cpp")
        output = ""

        def assemble(args, **kwargs):
            (self.root / args[args.index("-o") + 1]).write_text("sample")
            return subprocess.CompletedProcess(args, 0, output)

        self.run_driver.side_effect = assemble
        self.assertEqual(compiler.assembly(self.source, ["-Dprivate=public"]), "sample")
        args = self.run_driver.call_args.args[0]
        self.assertEqual(args[2:8], ["-S", "-flag", "-flag2", "-Iinclude",
                                     "-Dprivate=public", "-DSKIP_ASM"])
        output = "unexpected"
        with self.assertRaisesRegex(ValueError, "assembly: unexpected compiler output"):
            compiler.assembly(self.source)

    def test_dump_isolated_with_absolute_paths_and_fresh_output(self):
        compiler = cm.Compiler(self.config, cm.Warnings([]))
        write_dump = True

        def compile_dump(args, cwd, **kwargs):
            self.assertTrue(cwd.is_relative_to(self.root / "build/behaviour"))
            self.assertEqual(args[-1], (self.root / self.source).as_posix())
            self.assertIn("-I" + (self.root / "include").as_posix(), args)
            self.assertIn("-dd", args)
            self.assertIn("-DSKIP_ASM", args)
            self.assertIn("-DNONMATCHING", args)
            (cwd / args[args.index("-o") + 1]).write_bytes(object_file(CODE, [FIRST]))
            if write_dump:
                (cwd / "unit.cc.dbr").write_text(";; Function first")
            return subprocess.CompletedProcess(args, 0, "")

        self.run_driver.side_effect = compile_dump
        obj, dump = compiler.dump(self.source, True)
        self.assertEqual(obj.functions["first"].code, CODE)
        self.assertEqual(dump, ";; Function first")
        write_dump = False
        with self.assertRaises(FileNotFoundError):
            compiler.dump(self.source, True)

    def test_environment_and_pin_before_compile(self):
        os.environ.update(GOW_WIN32_RUNNER="runner", GOW_COMPILER_DIR=str(self.root))
        self.config["compiler_dir"] = "unused"
        compiler = cm.Compiler(self.config, cm.Warnings([]))
        self.assertEqual(compiler.command[:2], ["runner", self.driver.as_posix()])
        self.driver.write_bytes(b"wrong")
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            cm.Compiler(self.config, cm.Warnings([]))
        self.run_driver.assert_not_called()

    def test_compiler_markers_require_a_reason(self):
        self.config["game_compiler"]["text_markers"] = [dict(name="marker", why="")]
        with self.assertRaisesRegex(ValueError, "missing why"):
            cm.Compiler(self.config, cm.Warnings([]))

    def test_nonzero_exit_or_unexpected_output_fails(self):
        compiler = cm.Compiler(self.config, cm.Warnings([]))
        for status, text in ((1, ""), (0, "unexpected")):
            self.run_driver.side_effect = [subprocess.CompletedProcess([], status, text)]
            with self.assertRaisesRegex(ValueError, "check:"):
                compiler.compile(self.source, "check")


class DataChecks(unittest.TestCase):
    def check(self, normal, build=None):
        seg = cm.matches.unit_layout.Segment(0, BASE, BASE+8, ".data", "sample")
        data = {BASE: record(BASE)}
        elf = cm.elf32.Elf(object_file(CODE, address=BASE, executable=True))
        text = elf.section(".text")
        disc = Mock()
        disc.section.return_value = text
        check = cm.Check({"first": Definition(BASE, True, 8)}, data, disc if build else None,
                         units={"sample": {".data": seg}}, data=data)
        compiler = Mock()
        compiler.compile.side_effect = [(cm.matches.Unit(cm.elf32.Elf(object_file(CODE, [FIRST], **args)), ()),
                                         False) for args in (normal, build) if args is not None]
        problems = check.unit("src/sample.cpp", compiler)
        return check.totals.data, problems

    def test_hash_disc_raw_bytes_and_relocations(self):
        good = dict(data=CODE)
        bad = dict(data=words(1, 3))
        self.assertEqual(self.check(good), (8, []))
        self.assertEqual(self.check(good, good), (8, []))
        for normal, build, message in [(bad, None, "SHA-256"), (bad, bad, "first differing word"),
                                       (good, bad, "SKIP_ASM"),
                                       (good, dict(good, data_rel=[(0, 1, 2)]), "SKIP_ASM")]:
            count, problems = self.check(normal, build)
            self.assertEqual(count, 0)
            self.assertIn(message, problems[0])

    def test_empty_configured_section_fails(self):
        with self.assertRaisesRegex(ValueError, ".data configured for sample"):
            self.check({})
