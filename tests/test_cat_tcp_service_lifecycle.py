import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
STUBS = ROOT / "tests" / "host_stubs"
TCP_SERVICE = ROOT / "firmware" / "components" / "cat_tcp_service"
ROUTER = ROOT / "firmware" / "components" / "cat_router"
CONFIG = ROOT / "firmware" / "components" / "config_server" / "include"
TEST_SOURCE = ROOT / "tests" / "unit" / "cat_tcp_service_lifecycle_test.c"


class CatTcpServiceLifecycleTests(unittest.TestCase):
    def test_production_tcp_listener_stops_and_reconnects_with_radio(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for TCP lifecycle tests")
        with tempfile.TemporaryDirectory(prefix="opencat-tcp-lifecycle-") as temporary_directory:
            binary = Path(temporary_directory) / "cat_tcp_service_lifecycle_test"
            subprocess.run(
                [
                    compiler,
                    "-std=c11",
                    "-D_POSIX_C_SOURCE=200809L",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-pedantic",
                    "-pthread",
                    f"-I{STUBS}",
                    f"-I{TCP_SERVICE / 'include'}",
                    f"-I{ROUTER / 'include'}",
                    f"-I{CONFIG}",
                    str(TCP_SERVICE / "cat_tcp_service.c"),
                    str(ROUTER / "cat_router.c"),
                    str(TEST_SOURCE),
                    "-o",
                    str(binary),
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            result = subprocess.run(
                [str(binary)], check=True, capture_output=True, text=True, timeout=5
            )
            self.assertIn("OpenCAT TCP service lifecycle tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
