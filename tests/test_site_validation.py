import importlib.util
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("validate_site", ROOT / "scripts" / "validate_site.py")
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class SiteValidationTests(unittest.TestCase):
    def test_current_site_and_generated_firmware_manifest_pass(self):
        previous = MODULE.ERRORS[:]
        MODULE.ERRORS.clear()
        try:
            self.assertEqual(MODULE.main(), 0)
            self.assertEqual(MODULE.ERRORS, [])
        finally:
            MODULE.ERRORS[:] = previous


if __name__ == "__main__":
    unittest.main()
