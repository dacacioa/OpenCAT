import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "cat_router"
TEST_SOURCE = ROOT / "tests" / "unit" / "cat_router_test.c"
LIFECYCLE_TEST_SOURCE = ROOT / "tests" / "unit" / "cat_router_radio_lifecycle_test.c"


class CatRouterTests(unittest.TestCase):
    def test_router_fixtures_with_host_c_compiler(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable router tests")
        with tempfile.TemporaryDirectory(prefix="opencat-cat-router-") as temporary_directory:
            binary = Path(temporary_directory) / "cat_router_test"
            subprocess.run(
                [
                    compiler,
                    "-std=c11",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    f"-I{COMPONENT / 'include'}",
                    str(COMPONENT / "cat_router.c"),
                    str(TEST_SOURCE),
                    "-o",
                    str(binary),
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("CAT router tests passed.", result.stdout)

    def test_radio_disconnect_reconnect_lifecycle_with_host_c_compiler(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable router tests")
        with tempfile.TemporaryDirectory(prefix="opencat-cat-router-lifecycle-") as temporary_directory:
            binary = Path(temporary_directory) / "cat_router_radio_lifecycle_test"
            subprocess.run(
                [
                    compiler,
                    "-std=c11",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    f"-I{COMPONENT / 'include'}",
                    str(COMPONENT / "cat_router.c"),
                    str(LIFECYCLE_TEST_SOURCE),
                    "-o",
                    str(binary),
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("CAT router radio lifecycle tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
