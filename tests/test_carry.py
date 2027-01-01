"""tools/shaders/o2n_carry.py: a made-up light loop; what is dead goes, what is alive stays."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "shaders"))
import o2n_carry  # noqa: E402

LOOP = """#version 450
void main()
{
    precise float temp_1;
    precise float temp_2;
    precise float temp_3;
    precise float temp_4;
    precise float temp_5;
    precise float temp_6;
    precise float temp_7;
    int temp_8;
    int temp_9;
    int temp_10;
    int temp_11;
    int temp_12;
    bool temp_13;
    precise float temp_14;
    temp_13 = false;
    temp_8 = 0;
    temp_1 = 0.0;
    temp_2 = 0.0;
        do
        {
            temp_9 = temp_8;
            temp_3 = temp_1;
            temp_4 = temp_2;
            temp_5 = temp_3;
            temp_6 = temp_4;
            if (temp_9 != 3)
            {
                temp_5 = in_attr0.x;
                temp_10 = 1;
            }
            else
            {
                temp_10 = %s;
            }
            temp_12 = temp_10;
            temp_1 = temp_5;
            if (!(!((temp_12 & 1) != 0)))
            {
                temp_6 = temp_4 + temp_5;
            }
            temp_2 = temp_6;
            temp_11 = temp_9 + 1;
            temp_8 = temp_11;
            temp_14 = temp_6;
            if (temp_11 >= 5)
            {
                temp_13 = true;
                if (temp_13)
                {
                    break;
                }
            }
        }
        while (true);
    temp_7 = temp_14;
    out_attr0.x = temp_7;
    return;
}
"""


class Carry(unittest.TestCase):
    def test_dead_goes_alive_stays(self):
        out, n = o2n_carry.clear(LOOP % "0")
        self.assertEqual(n, 1)
        self.assertIn("temp_3 = 0.0;", out)
        self.assertIn("temp_4 = temp_2;", out)
        self.assertIn("temp_9 = temp_8;", out)

    def test_a_light_that_counts_keeps_it(self):
        text = LOOP % "1"
        self.assertEqual(o2n_carry.clear(text), (text, 0))

    def test_read_after_the_loop_keeps_it(self):
        text = (LOOP % "0").replace("temp_7 = temp_14;", "temp_7 = temp_14 + temp_1;")
        self.assertEqual(o2n_carry.clear(text), (text, 0))


if __name__ == "__main__":
    unittest.main()
