import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
USB_SERIAL = ROOT / "firmware" / "components" / "usb_serial"
USB_PARSER = ROOT / "firmware" / "components" / "usb_descriptor_parser"
TEST_SOURCE = ROOT / "tests" / "unit" / "usb_serial_id_test.c"


class UsbSerialIdTests(unittest.TestCase):
    def test_driver_vendor_product_matching(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for portable USB serial ID tests")
        with tempfile.TemporaryDirectory(prefix="opencat-usb-serial-id-") as temporary_directory:
            binary = Path(temporary_directory) / "usb_serial_id_test"
            subprocess.run(
                [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{USB_SERIAL / 'include'}", f"-I{USB_PARSER / 'include'}",
                 str(USB_SERIAL / "usb_serial_id.c"),
                 str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT USB serial ID tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
