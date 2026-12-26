"""The in-game menu (o2n/livemenu.h): its game.ini lines, qualities, words, buttons and file, with the runtime's own code."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class LiveMenu(unittest.TestCase):
    def test_menu(self):
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'livemenu'
            ini=Path(directory)/'game.ini'
            lines=(ROOT/'games/oot-test/patches/98-live-menu.ini').read_text().splitlines()
            ini.write_text('title_id = 0100000000000001\n'+'\n'.join(lines)+'\n')
            sources=['livemenu','config','modeplan','settings_model','util','pgate','upscale','bisect','patch','peek','log']
            subprocess.run(['cc','-O1','-g','-Wall','-Wextra','-fsanitize=address,undefined',
                            '-fno-omit-frame-pointer','-I',str(ROOT/'include'),str(ROOT/'tests/livemenu.c')]+
                           [str(ROOT/'src/common'/(s+'.c')) for s in sources]+['-o',str(binary)],check=True)
            result=subprocess.run([str(binary),str(ini)],capture_output=True,text=True,errors='replace')
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('livemenu passed',result.stdout)


if __name__=='__main__':unittest.main()
