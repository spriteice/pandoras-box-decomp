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
        for name in ("tools/objdiff_config.py", "tools/unit_layout.py", "tools/refmap.py",
                     od.unit_layout.CONFIG, "include/macro.inc", "include/test.h"):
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
        self.assertIn("--set-section-alignment .text=8 --set-section-alignment .data=1 "
                      f"--set-section-alignment .bss=1 {target}", result.stdout)
        for name in (base, target):
            path = self.root / name
            path.parent.mkdir(parents=True)
            path.touch()
        changed = ["-W", "include/test.h", "-W", "asm/matchings/game/unit/first.s"]
        result = subprocess.run(command + changed, cwd=self.root, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"objcopy {base}.sn {base}", result.stdout)
        self.assertIn("--assembly game/unit", result.stdout)
        result = subprocess.run(command + ["-W", od.unit_layout.CONFIG], cwd=self.root,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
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
        self.split("later", 32, ["nop", "nop", "jr $ra", "nop"], "a")
        self.split("first", 16, ["nop", "jr  $ra", "nop", "nop"], "z")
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
        self.split("first", 16, ["nop", "jr $ra", "nop", "nop"])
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

    def test_matching_data_offset_and_text_padding(self):
        path = self.folder / "first.s"
        seg = od.unit_layout.Segment(0, 64, 80, ".rodata", "game/unit")
        for address in (64, 72, 80):
            prefix = (".section .rodata\n.align 3\ndlabel dispatch\n"
                      f"  /* {address:x} {address:08x} {0:08x} */ .word first\n"
                      "enddlabel dispatch\n.section .text\n")
            self.split("first", 16, ["nop", "jr $ra", "nop", "nop"])
            path.write_text(prefix + path.read_text())
            if address == seg.end:
                with self.assertRaisesRegex(ValueError, "outside"):
                    od.assembly(self.root, "game/unit", {seg.kind: seg})
            else:
                source = od.assembly(self.root, "game/unit", {seg.kind: seg})
                self.assertIn(f".section .rodata\n.org {address-64:#x}", source)
                self.assertIn(".size first, . - first - 4", source)
                self.assertIn('.include "asm/matchings/game/unit/first.s"', source)
        with self.assertRaisesRegex(ValueError, "no .rodata entry"):
            od.assembly(self.root, "game/unit")

    @unittest.skipUnless(shutil.which("mips-linux-gnu-as"), "needs MIPS binutils")
    def test_assembler_keeps_table_relocations(self):
        import elf32

        self.split("first", 16, ["lui $2, %hi(dispatch)", "addiu $2, $2, %lo(dispatch)",
                                 "jr $ra", "nop"])
        path = self.folder / "first.s"
        path.write_text(".section .rodata\n.align 3\ndlabel dispatch\n"
                        f"  /* {8:x} {72:08x} {0:08x} */ .word first + 4\n"
                        "enddlabel dispatch\n.section .text\n" + path.read_text())
        seg = od.unit_layout.Segment(0, 64, 80, ".rodata", "game/unit")
        source = od.assembly(self.root, "game/unit", {seg.kind: seg})
        obj = self.root / "test.o"
        subprocess.run(["mips-linux-gnu-as", "-EL", "-march=r5900", "-mabi=eabi", "-G0",
                        "-no-pad-sections", "-I", od.ROOT / "include", "-o", obj],
                       cwd=self.root, input=source, text=True, check=True)
        elf = elf32.Elf(obj.read_bytes())
        table = elf.section(".rodata")
        self.assertEqual(table.size, 12)
        self.assertEqual([(r.offset, r.type) for r in elf.relocations if r.section == table.index],
                         [(8, od.matches.R_MIPS_32)])
        self.assertEqual([r.type for r in elf.relocations if r.section == elf.section(".text").index],
                         [od.matches.R_MIPS_HI16, od.matches.R_MIPS_LO16])

    @unittest.skipUnless(shutil.which("mips-linux-gnu-as"), "needs MIPS binutils")
    def test_assembler_takes_bare_vector_unit_registers(self):
        import elf32

        self.split("first", 16, ["vmulax.xyzw ACC, $vf1, $vf2x", "vdiv Q, $vf1x, $vf2x",
                                 "vaddi.x $vf1, $vf2, I", "vrinit R, $vf1x"])
        source = od.assembly(self.root, "game/unit")
        obj = self.root / "test.o"
        subprocess.run(["mips-linux-gnu-as", "-EL", "-march=r5900", "-mabi=eabi", "-G0",
                        "-no-pad-sections", "-I", od.ROOT / "include", "-o", obj],
                       cwd=self.root, input=source, text=True, check=True)
        elf = elf32.Elf(obj.read_bytes())
        self.assertEqual(elf.section(".text").size, 16)
        # The aliases must not become symbols of the target.
        self.assertFalse({"ACC", "Q", "I", "R"} & {s.name for s in elf.symbols})
