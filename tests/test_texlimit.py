"""How far texture_size cuts a texture (o2n/texlimit.h), on the host."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CC', 'cc')), 'host C compiler required')
class TexLimit(unittest.TestCase):
    def test_astc_stays_at_256_and_the_rest_as_set(self):
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / 'texlimit'
            subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-Wall', '-Wextra',
                            '-Werror', '-I', str(ROOT / 'include'), str(ROOT / 'tests/texlimit.c'),
                            '-o', str(exe)], check=True)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=20)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


if __name__ == '__main__':
    unittest.main()
