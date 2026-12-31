import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "cat_router"
TEST_SOURCE = ROOT / "tests" / "unit" / "cat_router_concurrency_test.c"


class CatRouterConcurrencyTests(unittest.TestCase):
    def test_synchronized_router_preserves_order_between_threads(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable router tests")
        with tempfile.TemporaryDirectory(prefix="opencat-router-sync-") as temporary_directory:
            binary = Path(temporary_directory) / "cat_router_concurrency_test"
            subprocess.run(
                [
                    compiler,
                    "-std=c11",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    "-pthread",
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
            self.assertIn("CAT router concurrency tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
