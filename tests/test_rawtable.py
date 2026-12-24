"""The pool table of raw memory when blocks outnumber rows (o2n/rawtable.h), on the host."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CC', 'cc')), 'host C compiler required')
class RawTable(unittest.TestCase):
    def test_joined_rows_keep_every_address_and_gpu_ones_go_last(self):
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / 'rawtable'
            subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-Wall', '-Wextra',
                            '-Werror', '-I', str(ROOT / 'include'), str(ROOT / 'tests/rawtable.c'),
                            '-o', str(exe)], check=True)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=20)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


if __name__ == '__main__':
    unittest.main()
