import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "ble_nus"
TEST_SOURCE = ROOT / "tests" / "unit" / "ble_nus_chunks_test.c"


class BleNusChunkTests(unittest.TestCase):
    def test_mtu_payload_chunking_with_host_compiler(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable BLE tests")
        with tempfile.TemporaryDirectory(prefix="opencat-ble-nus-") as temporary_directory:
            binary = Path(temporary_directory) / "ble_nus_chunks_test"
            subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{COMPONENT / 'include'}", str(COMPONENT / "ble_nus_chunks.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("BLE NUS chunk tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
