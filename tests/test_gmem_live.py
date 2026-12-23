"""The raw-address table's pieces kept from build to build against whole builds."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class GmemLive(unittest.TestCase):
    def test_same_ranges_as_a_whole_build(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / 'gmem_live'
            subprocess.run(['cc', '-O2', '-g', '-Wall', '-Wextra', '-Werror', '-I', str(ROOT / 'include'),
                            str(ROOT / 'tests/gmem_live.c'), str(ROOT / 'src/common/gmem.c'),
                            '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
