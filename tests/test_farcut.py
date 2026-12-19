"""The ground past a distance is not drawn (tools/shaders/o2n_farcut.py): where the cut goes."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/shaders"))
import o2n_farcut as fc  # noqa: E402

Y = ("    gl_Position.y = fma(temp_15, vp_c3.data[8].z, fma(temp_14, vp_c3.data[8].x, temp_13 * "
     "vp_c3.data[8].y)) + vp_c3.data[8].w;\n")
W = ("    gl_Position.w = fma(temp_15, vp_c3.data[10].z, fma(temp_14, vp_c3.data[10].x, temp_13 * "
     "vp_c3.data[10].y)) + vp_c3.data[10].w;")


class FarCut(unittest.TestCase):
    def test_the_cut_follows_the_last_row(self):
        g = fc.cut("void main()\n{\n    gl_Position.w = 1.0;\n" + Y + W + "\n    return;\n}\n", 115)
        self.assertIn(W + "\n    if (gl_Position.w > 115.0)", g)
        self.assertEqual(g.count("gl_Position.w > "), 1)

    def test_other_shaders_are_left(self):
        self.assertIsNone(fc.cut("void main()\n{\n    gl_Position.w = 1.0;\n}\n", 115))


if __name__ == "__main__":
    unittest.main()
