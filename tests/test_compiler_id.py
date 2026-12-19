"""Exercise survey commands with synthetic cases and compiler layouts."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from tools.compiler_id import run


class Survey(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.cases = root / "cases"
        self.tools = root / "compilers"
        self.work = root / "work"
        for directory in (self.cases, self.tools, self.work):
            directory.mkdir()
        self.orig = root / "original"
        self.orig.write_bytes(bytes(4))
        self.c = self.case("first.c")
        self.cpp = self.case("second.cpp")
        self.sn = self.compiler("sn", "bin/ee-gcc.exe")
        self.linux = self.compiler("linux", "bin/ee-gcc")
        self.mw = self.compiler("mw", "mwccps2.exe")
        self.enterContext(patch.multiple(run, CASES=str(self.cases), COMPILERS=str(self.tools),
                                         ORIG=str(self.orig), TEXT_FILE_OFFSET=0))
        self.driver = self.enterContext(patch.object(run.proc, "run", side_effect=self.invoke))
        self.assembler = self.enterContext(patch.object(subprocess, "run", side_effect=self.invoke))

    def case(self, filename):
        path = self.cases / filename
        path.write_text(f"// @addr 0x0 @size 0x4\nint {path.stem}(void);\n")
        return str(path)

    def compiler(self, name, driver):
        root = self.tools / name
        program = root / driver
        program.parent.mkdir(parents=True)
        program.touch()
        if driver.startswith("bin/"):
            helpers = root / "lib/gcc-lib/target/version"
            helpers.mkdir(parents=True)
            for helper in ("cc1", "cc1plus"):
                (helpers / (helper + program.suffix)).touch()
        return str(root)

    @staticmethod
    def invoke(cmd, cwd, **kwargs):
        (Path(cwd) / cmd[cmd.index("-o") + 1]).touch()
        return subprocess.CompletedProcess(cmd, 0, "", "")

    def survey(self, *args):
        with patch.object(sys, "argv", ["run.py", *args]), redirect_stdout(io.StringIO()) as out:
            run.main()
        return out.getvalue()

    def test_load_both_languages(self):
        self.assertEqual(run.load_cases([]), [("first", self.c, 0, 4), ("second", self.cpp, 0, 4)])
        self.assertEqual(run.load_cases(["first"]), [("first", self.c, 0, 4)])

    def test_duplicate_stem(self):
        self.case("second.c")
        with self.assertRaisesRegex(SystemExit, "duplicate.*second"):
            run.load_cases([])

    def test_language_and_default_flags(self):
        for compiler in (self.sn, self.linux, self.mw):
            for src, filename, language in ((self.c, "t.c", "c"), (self.cpp, "t.cpp", "c++")):
                with self.subTest(compiler=compiler, language=language):
                    run.compile_case(compiler, "-O2", src, self.work)
                    cmd = self.driver.call_args.args[0]
                    self.assertEqual(cmd[-1], filename)
                    self.assertEqual((self.work / filename).read_bytes(), Path(src).read_bytes())
                    if compiler == self.mw:
                        self.assertEqual(cmd[cmd.index("-lang") + 1], language)
                        self.assertEqual(cmd[cmd.index("-sdatathreshold") + 1], "0")
                    else:
                        self.assertNotIn("-lang", cmd)
                        self.assertEqual(cmd.count("-G0"), 1)

    def test_explicit_small_data(self):
        for flags in ("-O2 -G8", "-G 8 -O2", "-O3 -G0"):
            for compiler in (self.sn, self.linux, self.mw):
                with self.subTest(compiler=compiler, flags=flags):
                    run.compile_case(compiler, flags, self.c, self.work)
                    cmd = self.driver.call_args.args[0]
                    value = "0" if "-G0" in flags else "8"
                    if compiler == self.mw:
                        self.assertEqual(cmd[cmd.index("-sdatathreshold") + 1], value)
                        self.assertNotIn("-G", " ".join(cmd))
                    else:
                        self.assertEqual(cmd[cmd.index("-S" if compiler == self.linux else "-c") + 1:
                                             cmd.index("-o")], flags.split())
                        if compiler == self.linux:
                            asm = self.assembler.call_args.args[0]
                            self.assertEqual([arg for arg in asm if arg.startswith("-G")], ["-G" + value])

    def test_windows_runner(self):
        with patch.dict(os.environ, GOW_WIN32_RUNNER="runner"):
            for compiler in (self.sn, self.mw):
                run.compile_case(compiler, "-Os", self.cpp, self.work)
                self.assertEqual(self.driver.call_args.args[0][0], "runner")

    def test_report_and_skip_missing_frontend(self):
        next(Path(self.sn).rglob("cc1.exe")).unlink()
        with patch.object(run, "text_and_relocs", return_value=(bytes(4), {})):
            output = self.survey("--flags=-O2", "--flags=-Os")
        for name, status in (("linux", "yes"), ("mw", "yes"), ("sn", "no")):
            self.assertEqual(output.count(f"{name} C front end: {status}"), 1)
        self.assertEqual(output.count("error"), 2)
        self.assertEqual(self.driver.call_count, 10)
        self.assertNotIn("t.c", [call.args[0][-1] for call in self.driver.call_args_list
                                 if "ee-gcc.exe" in " ".join(call.args[0])])

    def test_blocked_driver(self):
        self.driver.side_effect = None
        self.driver.return_value = subprocess.CompletedProcess([], -signal.SIGSYS, "", "")
        output = self.survey("--only", "linux", "--flags=-O2", "--flags=-Os")
        self.assertIn("SIGSYS", output)
        self.assertEqual(output.count("error"), 4)
        self.driver.assert_called_once()

    def test_full_case_names(self):
        self.case("long_shared_prefix_a.cpp")
        self.case("long_shared_prefix_b.cpp")
        with patch.object(run, "text_and_relocs", return_value=(bytes(4), {})):
            output = self.survey("--only", "sn", "--flags=-Os")
        for suffix in ("a", "b"):
            self.assertIn("long_shared_prefix_" + suffix, output)

    def test_missing_threshold(self):
        obj, error = run.compile_case(self.sn, "-O2 -G", self.cpp, self.work)
        self.assertIsNone(obj)
        self.assertIn("-G", error)
        self.driver.assert_not_called()
