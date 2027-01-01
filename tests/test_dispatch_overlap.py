"""Compute dispatches side by side (o2n/overlap.h), on the host under sanitizers."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class DispatchOverlap(unittest.TestCase):
    def test_runs(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'dispatch_overlap'
            subprocess.run(['cc','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                            '-I',str(ROOT/'include'),str(ROOT/'tests/dispatch_overlap.c'),'-lm','-o',str(binary)],check=True)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('dispatch overlap passed',result.stdout)


if __name__=='__main__':unittest.main()
