"""Pages of lazy chunks given back and mapped again (o2n/commit.h), on the host under sanitizers."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class CommitPages(unittest.TestCase):
    def test_pages(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'commit_pages'
            subprocess.run(['cc','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                            '-I',str(ROOT/'include'),str(ROOT/'tests/commit_pages.c'),str(ROOT/'src/common/commit.c'),'-lm','-o',str(binary)],check=True)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('commit pages passed',result.stdout)


if __name__=='__main__':unittest.main()
