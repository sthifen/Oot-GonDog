"""Which RomFS a game folder gives: the folder, the packed RomFS or the image beside its name."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cc'), 'host C compiler required')
class DumpRomfs(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.binary = Path(self.tmp.name) / 'dump_romfs'
        subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-Werror', '-I', str(ROOT / 'include'),
                        str(ROOT / 'tests/dump_romfs.c'), str(ROOT / 'src/common/dump.c'),
                        str(ROOT / 'src/common/util.c'), '-o', str(self.binary)], check=True)
        self.game = Path(self.tmp.name) / 'game'
        exefs = self.game / 'updates/131072/exefs'
        exefs.mkdir(parents=True)
        for name in ('rtld', 'main', 'sdk', 'main.npdm'):
            (exefs / name).touch()

    def found(self):
        r = subprocess.run([str(self.binary), str(self.game)], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr)
        return r.stdout.split('\n')[:2]

    def test_each_form_alone(self):
        for name in ('romfs', 'romfs.o2n-pack', 'romfs.o2n-image'):
            with self.subTest(name):
                folder = self.game / 'updates/131072' / name
                folder.mkdir()
                self.assertEqual(self.found(), [str(self.game / 'updates/131072/romfs'), '131072'])
                folder.rmdir()

    def test_none(self):
        self.assertEqual(self.found(), ['', '0'])

    def test_an_image_in_the_update_wins_over_the_base_folder(self):
        (self.game / 'base/romfs').mkdir(parents=True)
        (self.game / 'updates/131072/romfs.o2n-image').mkdir()
        self.assertEqual(self.found(), [str(self.game / 'updates/131072/romfs'), '131072'])

    def test_an_image_is_no_exefs(self):
        (self.game / 'updates/196608/exefs.o2n-image').mkdir(parents=True)
        self.assertEqual(self.found(), ['', '0'])


if __name__ == '__main__':
    unittest.main()
