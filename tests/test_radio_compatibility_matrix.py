import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MATRIX = (ROOT / "docs" / "radios" / "COMPATIBILITY.md").read_text(encoding="utf-8")
SITE = (ROOT / "web" / "index.html").read_text(encoding="utf-8")


def markdown_rows():
    rows = []
    for line in MATRIX.splitlines():
        if not line.startswith("| ") or line.startswith("| Manufacturer") or line.startswith("|---"):
            continue
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        rows.append(cells)
    return rows


class RadioCompatibilityMatrixTests(unittest.TestCase):
    def test_matrix_covers_the_project_candidate_list(self):
        expected = [
            "QMX", "IC-7300", "QMX+", "QDX", "IC-705", "IC-7100", "IC-7610", "IC-9700",
            "IC-706MKIIG", "FT-891", "FT-710", "FT-991A", "FTDX10", "TS-590SG", "TS-890S",
            "KX2", "KX3", "K4", "G90", "X6100", "uSDX-compatible radios",
        ]
        self.assertEqual([row[1] for row in markdown_rows()], expected)

    def test_website_and_detailed_matrix_list_same_models(self):
        documentation_models = [row[1] for row in markdown_rows()]
        section = SITE.split('aria-labelledby="radios-heading"', 1)[1].split("</section>", 1)[0]
        website_models = re.findall(r"<tr><td>[^<]+</td><td>([^<]+)</td><td>", section)
        self.assertEqual(documentation_models, website_models)

    def test_only_qmx_has_initial_hardware_test_status(self):
        rows = markdown_rows()
        self.assertEqual(len(rows), 21)
        for row in rows:
            self.assertIn(row[6], {"Planned", "Theoretical compatibility", "Simulator tested",
                                   "Hardware tested", "Fully validated"})
        hardware_tested = [row[1] for row in rows if row[6] == "Hardware tested"]
        self.assertEqual(hardware_tested, ["QMX"])
        self.assertNotIn("Fully validated", [row[6] for row in rows])


if __name__ == "__main__":
    unittest.main()
