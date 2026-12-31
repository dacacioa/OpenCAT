import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "config_server"
TEST_SOURCE = ROOT / "tests" / "unit" / "opencat_config_test.c"


class OpenCatConfigTests(unittest.TestCase):
    def test_portable_config_validation(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable config tests")
        with tempfile.TemporaryDirectory(prefix="opencat-config-") as temporary_directory:
            binary = Path(temporary_directory) / "opencat_config_test"
            subprocess.run(
                [compiler, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{COMPONENT / 'include'}", str(COMPONENT / "opencat_config.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT config tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
