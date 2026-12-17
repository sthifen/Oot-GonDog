"""tools/shaders/o2n_stillwind.py: the plants' wind clock at one value."""
from pathlib import Path
import sys, unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools/shaders'))
import o2n_stillwind as sw


class StillWind(unittest.TestCase):
    def test_only_the_clock_changes(self):
        t,n=sw.still('a = cp_c3.data[7].y + cp_c3.data[7].x;\nb = abs(cp_c3.data[7].y) * cp_c4.data[7].y;\n')
        self.assertEqual(n,2)
        self.assertEqual(t,'a = 0.37 + cp_c3.data[7].x;\nb = abs(0.37) * cp_c4.data[7].y;\n')
        self.assertEqual(len(set(sw.KEYS)),10)


if __name__=='__main__':unittest.main()
