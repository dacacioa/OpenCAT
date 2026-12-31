import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
GENERATOR = ROOT / "scripts" / "generate_manifest.py"


class ManifestGeneratorTests(unittest.TestCase):
    def test_bridge_manifest_uses_actual_build_offsets_and_checksums(self):
        with tempfile.TemporaryDirectory(prefix="opencat-manifest-") as temporary_directory:
            root = Path(temporary_directory)
            build = root / "build"
            web = root / "web"
            build.mkdir()
            (build / "bootloader.bin").write_bytes(b"bootloader-test")
            (build / "partition-table.bin").write_bytes(b"partition-test")
            (build / "application.bin").write_bytes(b"app-test")
            flasher_args = {
                "extra_esptool_args": {"chip": "esp32s3"},
                "flash_files": {
                    "0x1000": "bootloader.bin",
                    "0x8000": "partition-table.bin",
                    "0x10000": "application.bin",
                },
            }
            (build / "flasher_args.json").write_text(json.dumps(flasher_args), encoding="utf-8")

            subprocess.run(
                [sys.executable, str(GENERATOR), "--build-dir", str(build), "--web-dir", str(web),
                 "--version", "0.1.0-dev.42", "--variant", "bridge"],
                check=True, capture_output=True, text=True,
            )

            manifest_path = web / "manifests" / "development-bridge.json"
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(manifest["name"], "OpenCAT Bridge")
            self.assertEqual(manifest["version"], "0.1.0-dev.42")
            self.assertEqual(manifest["builds"][0]["chipFamily"], "ESP32-S3")
            parts = manifest["builds"][0]["parts"]
            self.assertEqual([part["offset"] for part in parts], [0x1000, 0x8000, 0x10000])
            checksum_file = web / "firmware" / "development" / "bridge" / "SHA256SUMS"
            checksums = {
                line.split()[1]: line.split()[0]
                for line in checksum_file.read_text(encoding="utf-8").splitlines()
            }
            for part in parts:
                artifact = (manifest_path.parent / part["path"]).resolve()
                self.assertTrue(artifact.is_file())
                self.assertEqual(hashlib.sha256(artifact.read_bytes()).hexdigest(), checksums[artifact.name])


if __name__ == "__main__":
    unittest.main()
