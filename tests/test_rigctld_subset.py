import importlib.util
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MODULE_PATH = ROOT / "integrations" / "hamlib" / "rigctld_subset.py"
SPEC = importlib.util.spec_from_file_location("rigctld_subset", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class FakeBackend:
    def get_frequency_hz(self):
        return 14_074_000

    def get_mode(self):
        return "RTTY"

    def get_vfo(self):
        return "VFOA"


class RigctldSubsetTests(unittest.TestCase):
    def setUp(self):
        self.server = MODULE.RigctldSubset(
            FakeBackend(), MODULE.RigctldCapabilities("OpenCAT simulator", ("CW", "RTTY"), ("VFOA",))
        )

    def test_default_and_long_read_commands(self):
        self.assertEqual(self.server.handle_line("f\n"), "14074000\nVFOA\n")
        self.assertEqual(self.server.handle_line("\\get_mode"), "RTTY\n0\n")
        self.assertEqual(self.server.handle_line("v"), "VFOA\n")

    def test_mode_query_and_unsupported_write(self):
        self.assertEqual(self.server.handle_line("M ?"), "CW RTTY\n")
        self.assertEqual(self.server.handle_line("F 14074000"), "RPRT -1\n")


if __name__ == "__main__":
    unittest.main()
