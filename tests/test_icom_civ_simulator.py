import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests" / "simulators"))
import icom_civ_simulator


class IcomCivSimulatorTests(unittest.TestCase):
    def test_frequency_and_mode_queries_preserve_binary_frames(self):
        simulator = icom_civ_simulator.IcomCivSimulator()
        frequency_query = bytes.fromhex("FE FE 94 E0 03 FD")
        mode_query = bytes.fromhex("FE FE 94 E0 04 FD")

        self.assertEqual(
            simulator.feed(frequency_query + mode_query),
            bytes.fromhex("FE FE E0 94 03 00 40 07 14 00 FD FE FE E0 94 04 04 01 FD"),
        )

    def test_fragmented_frames_and_wrong_address(self):
        simulator = icom_civ_simulator.IcomCivSimulator(radio_address=0x94)
        query = bytes.fromhex("FE FE 94 E0 03 FD")

        self.assertEqual(simulator.feed(query[:3]), b"")
        self.assertEqual(simulator.feed(query[3:]), bytes.fromhex("FE FE E0 94 03 00 40 07 14 00 FD"))
        self.assertEqual(simulator.feed(bytes.fromhex("FE FE 98 E0 03 FD")), b"")

    def test_ignores_write_and_unknown_commands(self):
        simulator = icom_civ_simulator.IcomCivSimulator()

        self.assertEqual(simulator.feed(bytes.fromhex("FE FE 94 E0 05 00 FD")), b"")


if __name__ == "__main__":
    unittest.main()
