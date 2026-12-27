import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_matches as cm
import objdiff_config
import setup_toolchain
import unit_layout as ul
from tests.test_unit_layout import CONFIG


class Discovery(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.config = self.root / 'config'
        self.config.mkdir()
        self.src = self.root / "src/lib"
        self.src.mkdir(parents=True)
        self.wrapper = self.root / "src/lib.cpp"
        self.wrapper.write_text('#include "lib/sample.cpp"\n')
        (self.src / "sample.cpp").touch()
        (self.config / "regions.toml").write_text("[code]\nstart=64\nend=96\n")
        (self.config / "units.toml").write_text('[lib]\nregion="code"\ninitialiser=80\nstub=88\n')
        self.yaml = self.root / ul.CONFIG
        config = CONFIG.replace("lib/sample", "lib/00000048", 1)
        config = config.replace("lib/sample", "lib/00000068", 1).replace("lib/sample", "lib/00000070")
        self.yaml.write_text(config)
        self.bounds = {".text": range(64, 88), ".data": range(96, 112), ".rodata": range(112, 136)}

    def test_source_parts_missing_duplicate_commented_or_nested(self):
        (self.src / "sub").mkdir()
        (self.src / "sub/second.c").touch()
        (self.root / "src/other").mkdir()
        (self.root / "src/other/a.cpp").touch()
        first = self.wrapper.read_text()
        for code in ("", first*2, "// " + first, "/* " + first + " */\n"):
            self.wrapper.write_text(code+'#include "lib/sub/second.c"\n')
            with self.assertRaisesRegex(ValueError, "sample.cpp exactly once"):
                ul.sources(self.root)
        self.wrapper.write_text("#if 0\n"+first+"#endif\n")
        with self.assertRaisesRegex(ValueError, "unconditionally"):
            ul.sources(self.root)
        self.wrapper.write_text(first+'#include "lib/sub/second.c"\n')
        self.assertEqual(ul.sources(self.root), [Path("src/lib.cpp"), Path("src/other/a.cpp")])

    def test_address_names_dotted_and_missing_owner(self):
        spec = ul.read(self.root, bounds=self.bounds).units["lib"]
        self.assertEqual(list(spec.objects()), ["build/src/lib/00000048.cpp.o", "build/src/lib/00000068.c.o",
                                                "build/src/lib/00000070.c.o"])
        text = self.yaml.read_text()
        for name in ("lib/00000048", "lib/00000068", "lib/00000070"):
            self.yaml.write_text(text.replace(name, "lib/000000aa"))
            with self.assertRaisesRegex(ValueError, "expected "+name):
                ul.read(self.root, bounds=self.bounds)
        self.yaml.write_text(text)
        self.wrapper.unlink()
        with self.assertRaisesRegex(ValueError, "missing src/lib.cpp"):
            ul.read(self.root, bounds=self.bounds)

    def test_cut_bss_owner_address_and_linker_input(self):
        text = self.yaml.read_text().replace("name: storage }", "name: storage }\n"
                "      - { type: .bss, vram: 0x97, name: lib/00000097 }")
        self.yaml.write_text(text)
        spec = ul.read(self.root, bounds=self.bounds).units["lib"]
        self.assertEqual(list(spec.objects())[-1], "build/src/lib/00000097.c.o")
        self.assertEqual(dict(ul.make_units(self.root))["src/lib.cpp"], list(spec.objects()))
        for bad, reason in [("lib/00000096", "expected lib/00000097"), ("lib", "needs an address"),
                            ("bad/00000097", "no cpp unit")]:
            self.yaml.write_text(text.replace("lib/00000097", bad))
            with self.assertRaisesRegex(ValueError, reason):
                ul.read(self.root, bounds=self.bounds)

    def test_dropped_functions_need_a_reason_and_no_duplicate(self):
        units = self.config / "units.toml"
        text = units.read_text()
        row = '[[lib.dropped]]\nfunction="unused"\nwhy="reason"\n'
        units.write_text(text + row)
        self.assertEqual(ul.cuts(self.root)["lib"].dropped, {"unused"})
        for bad in (row*2, row.replace("reason", " "), row.replace("unused", ""), row + "size=8\n",
                    row.replace('"unused"', "1"), '[[lib.dropped]]\nfunction="unused"\n',
                    '[lib.dropped]\nfunction="unused"\nwhy="reason"\n'):
            units.write_text(text + bad)
            with self.subTest(bad), self.assertRaisesRegex(ValueError, "units.toml: lib: .*dropped"):
                ul.cuts(self.root)

    def test_objdiff_uses_linked_pieces(self):
        extra = "# function\n      - [0x20, cpp, lib/00000050]"
        self.yaml.write_text(self.yaml.read_text().replace("# function", extra))
        objdiff_config.write_config(self.root)
        project = json.loads((self.root / "objdiff.json").read_text())
        self.assertEqual(project["options"], {"function_reloc_diffs": "all"})
        self.assertEqual(project["units"], [
            dict(name=name, base_path=f"build/src/{name}.cpp.o", target_path=f"build/objdiff/target/{name}.o",
                 metadata=dict(source_path="src/lib.cpp")) for name in ("lib/00000048", "lib/00000050")])

    @unittest.skipUnless(shutil.which("make") and sys.platform == "linux", "needs GNU make")
    def test_make_groups_and_rebuilds_after_part_or_header_changes(self):
        shutil.copy(cm.ROOT / "Makefile", self.root)
        (self.root / "tools").symlink_to(cm.ROOT / "tools", target_is_directory=True)
        (self.root / "include").mkdir()
        (self.root / "include/head.h").touch()
        for path in ("toolchain.toml", "constants.toml", "symbol_addrs.txt"):
            (self.config / path).touch()
        result = list(ul.read(self.root, bounds=self.bounds).units["lib"].objects())
        cmd = ["make", "-n", *result]
        assembly = self.root / "missing.s"
        assembly.touch()
        obj = self.root / "build/missing.s.o"
        obj.parent.mkdir()
        obj.touch()
        out = subprocess.run(["make", "-n", "-W", "Makefile", "build/missing.s.o"], cwd=self.root,
                             capture_output=True, text=True, check=True)
        self.assertIn("--set-section-alignment .bss=1", out.stdout)
        (self.src / "detail.h").touch()
        for path in ["src/lib/sample.cpp", "include/head.h", "src/lib/detail.h"]:
            out = subprocess.run([*cmd, "-W", path], cwd=self.root, capture_output=True, text=True, check=True)
            self.assertEqual(out.stdout.count("ee-gcc.exe"), 1)
            self.assertIn("-Wa,-L", out.stdout)
            self.assertEqual(out.stdout.count("unit_pieces.py --cut lib"), 1)
            self.assertNotIn("objcopy", out.stdout)
            for name in ["build/src/lib.cpp.o", *result]:
                target = self.root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.touch()


class Settings(unittest.TestCase):
    def test_flags_and_splat(self):
        make = (cm.ROOT / "Makefile").read_text()
        game = setup_toolchain.load()["game_compiler"]
        for key, var in [("flags", "CXXFLAGS"), ("keep_labels", "KEEP_LABELS")]:
            self.assertEqual(game[key], re.search(rf"^{var} *:= (.+)$", make, re.M)[1])
        self.assertEqual(game["flags"].split(), ["-Os", "-G0", "-fno-exceptions", "-g", "-fno-rtti", "-fstrict-aliasing",
                                                  "-mvu0-use-vf0-vf31"])
        self.assertEqual(game["keep_labels"], "-Wa,-L")
        self.assertIn("\n  create_c_files: false\n", (cm.ROOT / ul.CONFIG).read_text())

    def test_warning_context_requires_immediate_allowed_warning(self):
        warnings = cm.Warnings([dict(file="src/part.cpp", warning="issue", why="test")])
        context = ("In file included from src/part.cpp:4,\n"
                   "                 from /tmp\\ccexaaaa.ii:1:\n"
                   "src/part.cpp: In function `void f()':\n")
        allowed = "src/part.cpp:4: warning: issue"
        for line in ("src/part.cpp: In method `S::S()':", "src/part.cpp: At top level:",
                     "src/part.cpp:4:   instantiated from here",
                     "src/part.cpp:4:   instantiated from `Q<int>::t()'"):
            self.assertEqual(warnings.check(f"{line}\n{allowed}"), [])
        self.assertEqual(warnings.check(context+allowed), [])
        for output in (context, context+allowed+"!", context+"note\n"+allowed, allowed+"\n"+context,
                       "error: bad: In function f:\n"+allowed):
            self.assertTrue(warnings.check(output))
