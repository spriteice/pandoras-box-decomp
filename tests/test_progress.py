from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import progress
from hash_functions import Record

BLOCK = f"{progress.BEGIN}\nold\n{progress.END}"


def records(*spans):
    return {address: Record(address, size, "0" * 64) for address, size in spans}


class Regions(unittest.TestCase):
    def load(self, text):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "regions.toml"
            path.write_text(text, encoding="utf-8")
            return progress.load_regions(path)

    def test_sorted_by_start(self):
        regions = self.load("[late]\nstart = 32\nend = 48\n[early]\nstart = 0\nend = 16\n")
        self.assertEqual([r.name for r in regions], ["early", "late"])

    def test_invalid_or_overlapping(self):
        for text in ("[a]\nstart = 16\nend = 16\n", "[a]\nstart = 0\n", "[a]\nstart = 0\nend = 1.5\n",
                     "[a]\nstart = true\nend = 8\n", "a = 1\n",
                     "[a]\nstart = 0\nend = 16\n[b]\nstart = 8\nend = 32\n"):
            with self.assertRaises(ValueError, msg=text):
                self.load(text)


class Tally(unittest.TestCase):
    def setUp(self):
        self.regions = [progress.Region("game", 0, 16), progress.Region("other", 32, 48)]
        self.records = records((0, 8), (8, 12), (20, 8), (28, 8), (36, 4))

    def test_by_start_with_the_rest_apart(self):
        counts, rest = progress.tally_functions(self.records, {0, 20, 36}, {8}, self.regions)
        # The record at 8 ends past its region; its start decides.
        self.assertEqual(counts["game"], progress.Count(2, 1, 1, 20, 8))
        self.assertEqual(counts["other"], progress.Count(1, 1, 0, 4, 4))
        self.assertEqual(rest, progress.Count(2, 1, 0, 16, 8))

    def test_addresses_must_be_single_records(self):
        for matched, near in (({4}, set()), (set(), {12}), ({0}, {0})):
            with self.assertRaises(ValueError):
                progress.tally_functions(self.records, matched, near, self.regions)

    def test_data_by_section(self):
        data = records((64, 16), (80, 8), (96, 4))
        counts = progress.tally_data(data, {64: ".data", 80: ".rodata", 96: ".rodata"}, {96})
        self.assertEqual(counts, {".data": progress.Count(1, 0, 0, 16, 0),
                                  ".rodata": progress.Count(2, 1, 0, 12, 4)})
        for sections, matched in (({64: ".data", 80: ".rodata"}, set()),
                                  ({64: ".data", 80: ".rodata", 96: ".rodata"}, {100})):
            with self.assertRaises(ValueError):
                progress.tally_data(data, sections, matched)


class Render(unittest.TestCase):
    def test_counts_rows_and_totals(self):
        regions = [progress.Region("game", 0x100000, 0x268000)]
        counts = {"game": progress.Count(5768, 7, 1, 1475240, 752)}
        rest = progress.Count(961, 0, 0, 211196, 0)
        data = {".rodata": progress.Count(7, 3, 0, 89368, 320), ".data": progress.Count(1, 0, 0, 0, 0)}
        lines = progress.render(regions, counts, rest, data).splitlines()
        self.assertEqual(lines[0], progress.BEGIN)
        self.assertEqual(lines[-1], progress.END)
        self.assertIn("| `game` | `0x00100000`-`0x00268000` | 7 / 5,768 | 1 | 752 / 1,475,240 | 0.05% |",
                      lines)
        self.assertIn(f"| {progress.REST} |  | 0 / 961 | 0 | 0 / 211,196 | 0.00% |", lines)
        self.assertIn("| All of `.text` |  | 7 / 6,729 | 1 | 752 / 1,686,436 | 0.04% |", lines)
        # Sections in name order; an empty total shows no share.
        self.assertLess(lines.index("| `.data` | 0 / 1 | 0 / 0 | - |"),
                        lines.index("| `.rodata` | 3 / 7 | 320 / 89,368 | 0.36% |"))

    def test_fake_count_between_tables(self):
        text = progress.render([], {}, progress.Count(), {}, marked=2)
        marker = "Functions marked `FAKEMATCH`: 2."
        self.assertEqual(text.count(marker), 1)
        self.assertLess(text.index("All of `.text`"), text.index(marker))
        self.assertLess(text.index(marker), text.index("| Data section"))

    def test_no_rest_row_when_regions_cover_everything(self):
        text = progress.render([progress.Region("game", 0, 8)], {"game": progress.Count(1, 1, 0, 8, 8)},
                               progress.Count(), {})
        self.assertNotIn(progress.REST, text)
        self.assertIn("| All of `.text` |  | 1 / 1 | 0 | 8 / 8 | 100.00% |", text)


class Update(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "status.md"

    def test_replaces_only_the_marked_block(self):
        self.assertEqual(progress.replace(f"head\n{BLOCK}\ntail\n", "new"), "head\nnew\ntail\n")

    def test_markers_once_and_in_order(self):
        for text in ("no markers", progress.BEGIN, progress.END, f"{progress.END}\n{progress.BEGIN}",
                     f"{BLOCK}\n{BLOCK}"):
            with self.assertRaises(ValueError, msg=text):
                progress.replace(text, "new")

    def test_check_reports_and_write_fixes(self):
        self.path.write_text(f"head\n{BLOCK}\n", encoding="utf-8")
        block = f"{progress.BEGIN}\nnew\n{progress.END}"
        self.assertIn("out of date", progress.update(self.path, block, False)[0])
        self.assertIn("old", self.path.read_text(encoding="utf-8"))
        self.assertEqual(progress.update(self.path, block, True), [])
        self.assertEqual(self.path.read_text(encoding="utf-8"), f"head\n{block}\n")
        self.assertEqual(progress.update(self.path, block, False), [])


class Repository(unittest.TestCase):
    def test_status_and_regions_parse(self):
        root = Path(__file__).resolve().parents[1]
        self.assertTrue(progress.load_regions(root / progress.REGIONS))
        progress.replace((root / progress.STATUS).read_text(encoding="utf-8"), "")


if __name__ == "__main__":
    unittest.main()
