import json
from pathlib import Path, PurePosixPath, PureWindowsPath
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import objdiff_config as od


class Objdiff(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "test project"
        self.folder = self.root / "asm/matchings/game/unit"
        self.folder.mkdir(parents=True)
        (self.root / "src/game").mkdir(parents=True)
        (self.root / "src/game/unit.cpp").touch()
        (self.root / "config").mkdir()
        (self.root / "config/symbol_addrs.txt").write_text(
            "later = 0x20; // type:func size:0x10\n"
            "first = 0x10; // type:func size:0x10\n")

    def test_linux_and_drive_paths(self):
        self.assertEqual(od.wsl_path(PurePosixPath("/mnt/x/one two")), "/mnt/x/one two")
        self.assertEqual(od.wsl_path(PureWindowsPath(r"X:\one two\repo")), "/mnt/x/one two/repo")
        for bad in ("relative", "X:relative", r"\\server\share\repo"):
            with self.subTest(path=bad), self.assertRaises(ValueError):
                od.wsl_path(PureWindowsPath(bad))

    def test_project(self):
        (self.root / "src/unit.cpp").touch()
        (self.root / "src/game/helper.h").touch()
        od.write_config(self.root)
        out = self.root / "objdiff.json"
        project = json.loads(out.read_text())
        self.assertEqual(project["custom_make"], "wsl")
        self.assertEqual(project["custom_args"], [
            "-d", "gow-decomp", "--cd", od.wsl_path(self.root), "--",
            "sh", "tools/limit.sh", "make", "objdiff"])
        self.assertTrue(project["build_base"])
        self.assertFalse(project["build_target"])
        self.assertEqual(project["options"], {"function_reloc_diffs": "all"})
        self.assertEqual(project["units"], [
            {"name": name, "target_path": f"build/objdiff/target/{name}.o",
             "base_path": f"build/src/{name}.cpp.o", "metadata": {"source_path": f"src/{name}.cpp"}}
            for name in ("game/unit", "unit")])
        # A rebuild with an unchanged project must not trigger a config reload.
        before = out.stat().st_mtime_ns
        od.write_config(self.root)
        self.assertEqual(out.stat().st_mtime_ns, before)

    def test_other_source_extensions_and_unit_collision(self):
        (self.root / "src/other.c").touch()
        od.write_config(self.root)
        units = json.loads((self.root / "objdiff.json").read_text())["units"]
        self.assertEqual([u["base_path"] for u in units],
                         ["build/src/game/unit.cpp.o", "build/src/other.c.o"])
        (self.root / "src/other.cpp").touch()
        with self.assertRaisesRegex(ValueError, "duplicate"):
            od.write_config(self.root)

    @unittest.skipUnless(shutil.which("make") and sys.platform == "linux", "needs GNU make")
    def test_make_uses_link_objects_and_assembly_flags(self):
        for name in ("tools/objdiff_config.py", "include/macro.inc", "include/test.h"):
            path = self.root / name
            path.parent.mkdir(exist_ok=True)
            path.touch()
        self.split("first", 16, ["nop"] * 4)
        base = "build/src/game/unit.cpp.o"
        target = "build/objdiff/target/game/unit.o"
        command = ["make", "-n", "-f", od.ROOT / "Makefile", "objdiff", base]
        result = subprocess.run(command, cwd=self.root, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.count(f"objcopy {base}.sn {base}"), 1)
        self.assertIn("--assembly game/unit", result.stdout)
        self.assertIn("-march=r5900", result.stdout)
        self.assertIn(f"--set-section-alignment .text=8 {target}", result.stdout)
        for name in (base, target):
            path = self.root / name
            path.parent.mkdir(parents=True)
            path.touch()
        changed = ["-W", "include/test.h", "-W", "asm/matchings/game/unit/first.s"]
        result = subprocess.run(command + changed, cwd=self.root, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"objcopy {base}.sn {base}", result.stdout)
        self.assertIn("--assembly game/unit", result.stdout)
        # An existing target cannot stand in for a missing split.
        shutil.rmtree(self.folder)
        result = subprocess.run(command, cwd=self.root, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)

    @unittest.skipUnless(shutil.which("make") and sys.platform == "linux", "needs GNU make")
    def test_make_can_still_compile_a_scratch_copy(self):
        (self.root / "build").mkdir()
        (self.root / "build/copy.cpp").touch()
        command = ["make", "-n", "-f", od.ROOT / "Makefile", "build/build/copy.cpp.o"]
        result = subprocess.run(command, cwd=self.root, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("objcopy build/build/copy.cpp.o.sn build/build/copy.cpp.o", result.stdout)

    def split(self, name, start, ops, filename=None):
        lines = [f"glabel {name}"]
        for i, op in enumerate(ops):
            addr = start + i * 4
            lines.append(f"  /* {addr:x} {addr:08x} {0:08x} */ {op}")
        lines.append(f"endlabel {name}")
        (self.folder / f"{filename or name}.s").write_text("\n".join(lines) + "\n")

    def test_assembly_in_address_order_and_padding(self):
        self.split("later", 32, ["nop", "nop", "jr $31", "nop"], "a")
        self.split("first", 16, ["nop", "jr  $31", "nop", "nop"], "z")
        source = od.assembly(self.root, "game/unit")
        self.assertIn('.include "macro.inc"', source)
        self.assertIn(".set noat", source)
        self.assertIn(".set noreorder", source)
        self.assertLess(source.index('.include "asm/matchings/game/unit/z.s"'),
                        source.index('.include "asm/matchings/game/unit/a.s"'))
        self.assertIn(".size first, . - first - 4", source)
        self.assertNotIn(".size later", source)

    def test_missing_or_stale_split(self):
        with self.assertRaisesRegex(ValueError, "no .*assembly"):
            od.assembly(self.root, "game/unit")
        for label, address in [("unknown", 16), ("first", 32)]:
            self.split(label, address, ["nop"] * 4, "sample")
            with self.subTest(label=label), self.assertRaises(ValueError):
                od.assembly(self.root, "game/unit")

    def test_labelled_nop_is_not_padding(self):
        self.split("first", 16, ["nop", "jr $31", "nop", "nop"])
        path = self.folder / "first.s"
        lines = path.read_text().splitlines()
        lines.insert(-2, ".Ltarget:")
        path.write_text("\n".join(lines) + "\n")
        self.assertNotIn(".size first", od.assembly(self.root, "game/unit"))

    def test_duplicate_and_incomplete_split(self):
        self.split("first", 16, ["nop"] * 4)
        self.split("first", 16, ["nop"] * 4, "duplicate")
        with self.assertRaisesRegex(ValueError, "duplicate"):
            od.assembly(self.root, "game/unit")
        self.split("later", 32, ["nop"] * 3, "duplicate")
        with self.assertRaisesRegex(ValueError, "size"):
            od.assembly(self.root, "game/unit")
