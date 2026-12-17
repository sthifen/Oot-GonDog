"""Plants that stand still (tools/shaders/o2n_stillwind.py): what is replaced, and in which shaders."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "shaders"))
import o2n_stillwind as sw  # noqa: E402

PLANT = """a = fma(cp_c3.data[7].y, 403.677948, b);
c = cp_c3.data[7].x + cp_c3.data[17].x + cp_c4.data[7].y;
    p = textureLod(cp_t_tcb_8, vec2(fma(a, b, (-(c))), d), 0.0).xyw;
h = textureLod(cp_t_tcb_A, vec3(a, b, c), 0.0).x;
f = (-(d)) + cp_c3.data[16].w;
"""


class StillWind(unittest.TestCase):
    def test_wind_and_push(self):
        text, n, push, dist = sw.still(PLANT)
        self.assertEqual((n, push, dist), (1, 1, 0))
        self.assertIn("fma(0.37, 403.677948, b)", text)
        self.assertIn("c = 0.0 + cp_c3.data[17].x + cp_c4.data[7].y;", text)
        self.assertIn("d), 0.0).xyw * vec3(0.0, 0.0, 1.0);", text)
        self.assertIn("vec3(a, b, c), 0.0).x;", text)
        self.assertIn("+ cp_c3.data[16].w;", text)

    def test_distance(self):
        text, _, _, dist = sw.still(PLANT, 0.6)
        self.assertEqual(dist, 1)
        self.assertIn("+ (cp_c3.data[16].w * 0.6);", text)

    def test_other_shaders_stay(self):
        text = "a = cp_c3.data[7].y * 2.0;"
        self.assertEqual(sw.still(text), (text, 0, 0, 0))


if __name__ == "__main__":
    unittest.main()
