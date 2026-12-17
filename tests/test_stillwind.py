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

    LISTS=("x = 403.677948;\n"
           "    temp_1 = (floatBitsToInt((temp_8 + temp_9) * 1.0) ^ floatBitsToInt(temp_9)) * 0xBB40E64D;\n"
           "    temp_2 = (floatBitsToInt(fma(temp_8, temp_7, temp_9) * 1.0)) * 0xBB40E64D;\n"
           "    temp_3 = temp_4;\n"
           "    temp_5 = unpackUint2x32(ballotARB(((temp_3 & (temp_6 ? -1 : 0)) != 0))).x;\n"
           "    temp_7 = unpackUint2x32(ballotARB((((!temp_6 ? -1 : 0) & temp_3) != 0))).x;\n")

    def test_blades_left_out_by_place(self):
        text,done=sw.thin(self.LISTS,0.5)
        self.assertTrue(done)
        self.assertIn("temp_3 = (uint(temp_2) * 0x9E3779B1u >> 24) < 128u ? (temp_4) : 0;",text)
        self.assertEqual(text.count("ballotARB"),2)

    def test_blades_whole_or_not_a_list(self):
        self.assertEqual(sw.thin(self.LISTS,1.0),(self.LISTS,False))
        self.assertEqual(sw.thin("x = 403.677948;\n",0.5),("x = 403.677948;\n",False))


if __name__ == "__main__":
    unittest.main()
