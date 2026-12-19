import os
import sys
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "shaders"))
import o2n_farfog as ff  # noqa: E402

GLSL = """
        temp_37 = sqrt(fma(temp_9, temp_9, fma(temp_9 * temp_35, temp_9 * temp_35, temp_9 * temp_34)));
        if (!(0.0 != fp_c4.data[101].z))
        {
            temp_48 = texture(fp_t_tcb_12, vec2(0.0)).xyz;
        }
        else
        {
            temp_63 = texture(fp_t_tcb_12, vec2(1.0)).xyz;
        }
        temp_29 = fma((-(temp_21)) + temp_98, temp_101, temp_21);
        temp_30 = fma((-(temp_22)) + temp_99, temp_101, temp_22);
        temp_31 = fma((-(temp_23)) + temp_100, temp_101, temp_23);
"""

WALL = """
    temp_0 = in_attr1.x;
    temp_1 = in_attr1.y;
    temp_9 = fma(temp_3, fp_c3.data[158].z, fp_c3.data[157].x);
    temp_27 = !(!(temp_3 <= 0.999899983));
    temp_102 = temp_29;
    temp_103 = temp_30;
    temp_104 = temp_31;
    if (!(!temp_11))
"""


class FarFog(unittest.TestCase):
    def test_haze(self):
        s = ff.haze(GLSL, 100, 300, 0.5)
        self.assertIn("(temp_37 - 100.0) * 0.005", s)
        self.assertEqual(s.count("o2n_sky = temp_48;"), 1)
        self.assertNotIn("o2n_sky = temp_63;", s)
        self.assertLess(s.index("temp_31 = fma("), s.index("temp_31 = mix("))

    def test_other_shader(self):
        with self.assertRaises(ValueError):
            ff.haze(GLSL.replace("temp_101, temp_22", "temp_102, temp_22"), 100, 300, 0.5)

    def test_wall(self):
        s = ff.wall(WALL, 16, 46, 1)
        self.assertIn("smoothstep(16.0, 46.0, abs(temp_9) * o2n_l)", s)
        self.assertIn("o2n_a *= 1.0;", s)
        self.assertLess(s.index("temp_104 = temp_31;"), s.index("temp_104 = mix("))
        self.assertLess(s.index("temp_104 = mix("), s.index("if (!(!temp_11))"))
        with self.assertRaises(ValueError):
            ff.wall(WALL.replace("0.999899983", "0.5"), 16, 46, 1)


if __name__ == "__main__":
    unittest.main()
