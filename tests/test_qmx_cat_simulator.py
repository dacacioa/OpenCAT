import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests" / "simulators"))
import qmx_cat_simulator


class QmxCatSimulatorTests(unittest.TestCase):
    def test_read_only_queries_return_documented_shapes(self):
        simulator = qmx_cat_simulator.QmxCatSimulator(frequency_hz=14_074_000, mode=6)

        self.assertEqual(simulator.feed(b"FA;MD;"), b"FA00014074000;MD6;")
        response = simulator.feed(b"IF;")
        self.assertTrue(response.startswith(b"IF00014074000     +00000000006"))
        self.assertTrue(response.endswith(b"00000 ;"))

    def test_fragmented_and_coalesced_commands_preserve_order(self):
        simulator = qmx_cat_simulator.QmxCatSimulator()

        self.assertEqual(simulator.feed(b"F"), b"")
        self.assertEqual(simulator.feed(b"A;M"), b"FA00007074000;")
        self.assertEqual(simulator.feed(b"D;IF;"), b"MD6;IF00007074000     +00000000006" + b"000000 ;")

    def test_write_unknown_and_malformed_commands_are_ignored(self):
        simulator = qmx_cat_simulator.QmxCatSimulator()

        self.assertEqual(simulator.feed(b"FA14074000;TX;ZZ;FA;"), b"FA00007074000;")
        self.assertEqual(simulator.feed(b"\x00FA;\rMD;"), b"")

    def test_oversized_command_is_discarded_until_terminator(self):
        simulator = qmx_cat_simulator.QmxCatSimulator(max_command_bytes=4)

        self.assertEqual(simulator.feed(b"ABCDEFA;MD;"), b"MD6;")

    def test_rejects_invalid_initial_state(self):
        with self.assertRaises(ValueError):
            qmx_cat_simulator.QmxCatSimulator(frequency_hz=100_000_000_000)
        with self.assertRaises(ValueError):
            qmx_cat_simulator.QmxCatSimulator(mode=2)


if __name__ == "__main__":
    unittest.main()
