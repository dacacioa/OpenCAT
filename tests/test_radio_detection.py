import pathlib
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]


class RadioDetectionTests(unittest.TestCase):
    def test_profile_detection_fixtures_with_host_compiler(self):
        with tempfile.TemporaryDirectory() as temporary_directory:
            executable = pathlib.Path(temporary_directory) / "radio_detection_test"
            subprocess.run(
                [
                    "cc",
                    "-std=c11",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-Ifirmware/components/radio_detection/include",
                    "firmware/components/radio_detection/radio_detection.c",
                    "tests/unit/radio_detection_test.c",
                    "-o",
                    str(executable),
                ],
                cwd=ROOT,
                check=True,
            )
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
