import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "rigctld_backend"
TEST_SOURCE = ROOT / "tests" / "unit" / "qmx_rigctld_test.c"


class QmxRigctldBackendTests(unittest.TestCase):
    def test_portable_backend_with_host_compiler(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable rigctld backend tests")
        with tempfile.TemporaryDirectory(prefix="opencat-rigctld-backend-") as temporary_directory:
            binary = Path(temporary_directory) / "qmx_rigctld_test"
            subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{COMPONENT / 'include'}", str(COMPONENT / "qmx_rigctld.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT QMX rigctld backend tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
