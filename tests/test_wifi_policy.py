import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CONFIG = ROOT / "firmware" / "components" / "config_server"
WIFI = ROOT / "firmware" / "components" / "wifi_service"
TEST_SOURCE = ROOT / "tests" / "unit" / "wifi_policy_test.c"


class WifiPolicyTests(unittest.TestCase):
    def test_mdns_dependency_is_declared_by_wifi_component(self):
        manifest = (WIFI / "idf_component.yml").read_text(encoding="utf-8")
        component_cmake = (WIFI / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn('espressif/mdns: "==1.15.1"', manifest)
        self.assertIn("mdns", component_cmake)

    def test_portable_wifi_policy(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable Wi-Fi policy tests")
        with tempfile.TemporaryDirectory(prefix="opencat-wifi-") as temporary_directory:
            binary = Path(temporary_directory) / "wifi_policy_test"
            subprocess.run(
                [compiler, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{CONFIG / 'include'}", f"-I{WIFI / 'include'}",
                 str(CONFIG / "opencat_config.c"), str(WIFI / "wifi_policy.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT Wi-Fi policy tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
