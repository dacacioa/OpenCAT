import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "rigctld_backend"
ROUTER = ROOT / "firmware" / "components" / "cat_router"
TCP_SERVICE_SOURCE = ROOT / "firmware" / "components" / "cat_tcp_service" / "cat_tcp_service.c"
TEST_SOURCE = ROOT / "tests" / "unit" / "qmx_rigctld_test.c"


class QmxRigctldBackendTests(unittest.TestCase):
    def test_tcp_listener_uses_distinct_router_owners(self):
        source = TCP_SERVICE_SOURCE.read_text(encoding="utf-8")
        self.assertIn("OPENCAT_CAT_CLIENT_RIGCTLD", source)
        self.assertIn("? OPENCAT_CAT_CLIENT_RIGCTLD", source)
        self.assertIn(": OPENCAT_CAT_CLIENT_TCP", source)
        self.assertIn("opencat_cat_router_claim(service->router, service_client(service))", source)

    def test_portable_backend_with_host_compiler(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable rigctld backend tests")
        with tempfile.TemporaryDirectory(prefix="opencat-rigctld-backend-") as temporary_directory:
            binary = Path(temporary_directory) / "qmx_rigctld_test"
            subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{COMPONENT / 'include'}", f"-I{ROUTER / 'include'}",
                 str(COMPONENT / "qmx_rigctld.c"), str(COMPONENT / "qmx_router_transaction.c"),
                 str(ROUTER / "cat_router.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT QMX rigctld backend tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
