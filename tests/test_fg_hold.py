"""How long a made picture and its frame stay (o2n_fg_hold), on the host under sanitizers."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class FgHold(unittest.TestCase):
    def test_hold(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'fg_hold'
            subprocess.run(['cc','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                            '-I',str(ROOT/'include'),str(ROOT/'tests/fg_hold.c'),'-lm','-o',str(binary)],check=True)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('fg hold passed',result.stdout)


if __name__=='__main__':unittest.main()
