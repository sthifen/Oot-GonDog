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


if __name__ == "__main__":
    unittest.main()
