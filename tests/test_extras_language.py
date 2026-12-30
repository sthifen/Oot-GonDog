"""Exercise the companion's Extras listing on the host without a game dump."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "gondog/app"
ZSTD = ROOT / "third_party/zbic"


class ExtrasLanguage(unittest.TestCase):
    def test_prepared_extras(self):
        with tempfile.TemporaryDirectory() as directory:
            obj = Path(directory) / "zstd.o"
            binary = Path(directory) / "extras_language"
            strip = "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"
            subprocess.run(["cc", "-c", ZSTD / "zstd.c", "-o", obj], check=True)
            subprocess.run([
                "c++", "-std=c++20", "-O1", "-ffunction-sections", "-fdata-sections",
                "-I", APP / "include", "-I", ZSTD, APP / "test/extras_language_test.cpp",
                APP / "source/mods.cpp", obj, strip, "-o", binary,
            ], check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
