"""Repository rules that are checked by tests (docs/contributing.md)."""
import os
import re
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_addresses
import check_decls
import check_layout
import check_offsets
import check_sources
import cxx_scan
import gitenv  # noqa: E402
import setup_toolchain
PLACEHOLDER = re.compile(r"\b(func|D|B|jtbl|handler|Class)_[0-9A-Fa-f]{8}\b")
TOOL_SUFFIXES = (".py", ".sh", ".cmd", ".toml")


def tracked():
    out = gitenv.run(["ls-files", "-z"], ROOT, check=True, capture_output=True).stdout.decode()
    return [p for p in out.split("\0") if p]


class Rules(unittest.TestCase):
    def test_source_rules(self):
        self.assertEqual(check_sources.repository(cxx_scan.scan()), [])

    def test_declaration_rules(self):
        self.assertEqual(check_decls.check(cxx_scan.scan()), [])

    def test_offset_rules(self):
        self.assertEqual(check_offsets.repository(cxx_scan.scan()), [])

    def test_address_rules(self):
        self.assertEqual(check_addresses.repository(cxx_scan.scan()), [])

    def test_layout(self):
        config = setup_toolchain.load()
        directory = os.environ.get("GOW_COMPILER_DIR", config["compiler_dir"])
        if not os.path.isdir(os.path.join(directory, config["game_compiler"]["name"])):
            self.skipTest("game compiler not installed")
        if not shutil.which(os.environ.get("GOW_WIN32_RUNNER", "wine")):
            self.skipTest("game compiler runner not installed")
        self.assertEqual(check_layout.check(cxx_scan.scan()), [])

    def test_no_readme(self):
        # Everything is recorded under docs/; there is no README file anywhere.
        self.assertEqual([p for p in tracked() if os.path.basename(p).lower().startswith("readme")], [])

    def test_agent_entry_points_lead_to_docs(self):
        for name in ("AGENTS.md", "CLAUDE.md"):
            with open(os.path.join(ROOT, name), encoding="utf-8") as f:
                self.assertIn("docs/agents.md", f.read(), name)

    def test_class_placeholder_pattern(self):
        self.assertTrue(PLACEHOLDER.fullmatch(f"Class_{16:08X}"))

    def test_no_placeholder_symbols_in_tools(self):
        # Addresses and symbol names live in config/, never in tools.
        bad = []
        for path in tracked():
            if path.startswith(("tools/", "tests/")) and path.endswith(TOOL_SUFFIXES):
                with open(os.path.join(ROOT, path), encoding="utf-8") as f:
                    for n, line in enumerate(f, 1):
                        if PLACEHOLDER.search(line):
                            bad.append(f"{path}:{n}")
        self.assertEqual(bad, [])

    def test_splat_leaves_the_tracked_macro_files_alone(self):
        # splat rewrites include/include_asm.h on every split unless told not
        # to, dropping the SKIP_ASM guard the match check relies on.
        with open(os.path.join(ROOT, "config", "SCUS_973.99.yaml"), encoding="utf-8") as f:
            options = f.read().split("\nsegments:", 1)[0]
        self.assertRegex(options, r"\n  generate_asm_macros_files: false\n")
        # Decompiled functions' original code goes where the tools expect
        # it (hash_functions.MATCHINGS under asm/), for objdiff.
        self.assertRegex(options, r"\n  asm_path: asm\n")
        self.assertRegex(options, r"\n  disassemble_all: true\n")
        self.assertNotRegex(options, r"\n\s*matchings_path\s*:")
        with open(os.path.join(ROOT, "include", "include_asm.h"), encoding="utf-8") as f:
            self.assertIn("!defined(SKIP_ASM)", f.read())

    def test_docs_links_resolve(self):
        link = re.compile(r"\]\(([^)#:]+)(#[^)]*)?\)")
        bad = []
        for path in tracked():
            if not path.endswith(".md"):
                continue
            base = os.path.dirname(os.path.join(ROOT, path))
            with open(os.path.join(ROOT, path), encoding="utf-8") as f:
                for target, _ in link.findall(f.read()):
                    if not os.path.exists(os.path.normpath(os.path.join(base, target))):
                        bad.append(f"{path} -> {target}")
        self.assertEqual(bad, [])


if __name__ == "__main__":
    unittest.main()
