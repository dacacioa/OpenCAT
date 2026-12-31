import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "rigctld_backend"
ROUTER = ROOT / "firmware" / "components" / "cat_router"
TEST_SOURCE = ROOT / "tests" / "unit" / "icom_civ_rigctld_test.c"


class IcomCivRigctldBackendTests(unittest.TestCase):
    def test_portable_backend_and_fragmented_router_transaction(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable CI-V backend tests")
        with tempfile.TemporaryDirectory(prefix="opencat-icom-rigctld-") as temporary_directory:
            binary = Path(temporary_directory) / "icom_civ_rigctld_test"
            subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{COMPONENT / 'include'}", f"-I{ROUTER / 'include'}",
                 str(COMPONENT / "icom_civ_rigctld.c"),
                 str(COMPONENT / "icom_civ_router_transaction.c"),
                 str(ROUTER / "cat_router.c"), str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT IC-7300 CI-V rigctld backend tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
