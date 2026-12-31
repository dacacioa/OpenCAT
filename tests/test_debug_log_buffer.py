import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
COMPONENT = ROOT / "firmware" / "components" / "debug_log"
TEST_SOURCE = ROOT / "tests" / "unit" / "debug_log_buffer_test.c"


class DebugLogBufferTests(unittest.TestCase):
    def test_ring_wrap_and_bounded_snapshots(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A C compiler is required for debug log buffer tests")
        with tempfile.TemporaryDirectory(prefix="opencat-log-buffer-") as temporary_directory:
            temporary_path = Path(temporary_directory)
            freertos_path = temporary_path / "freertos"
            freertos_path.mkdir()
            (freertos_path / "FreeRTOS.h").write_text("#pragma once\n", encoding="utf-8")
            (freertos_path / "portmacro.h").write_text(
                "#pragma once\ntypedef int portMUX_TYPE;\n"
                "#define portMUX_INITIALIZER_UNLOCKED 0\n"
                "#define portENTER_CRITICAL(mux) ((void)(mux))\n"
                "#define portEXIT_CRITICAL(mux) ((void)(mux))\n",
                encoding="utf-8",
            )
            binary = temporary_path / "debug_log_buffer_test"
            subprocess.run(
                [compiler, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                 f"-I{temporary_path}", f"-I{COMPONENT / 'include'}",
                 str(COMPONENT / "debug_log_buffer.c"), str(TEST_SOURCE), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            result = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
            self.assertIn("OpenCAT debug log ring tests passed.", result.stdout)


if __name__ == "__main__":
    unittest.main()
