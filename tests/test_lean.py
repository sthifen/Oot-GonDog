"""tools/shaders/o2n_lean.py: which leaves stay, how they grow, and that nothing changes at 0."""
import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "shaders"))
import o2n_lean as ol  # noqa: E402

HEAD = """layout (binding = 0, std140) uniform _support_buffer
{
    uint alpha_test;
    int tfe_vertex_count;
} support_buffer;

void main()
{
"""
REC = """        temp_%d = temp_9 + 0x4B050;
        cp_s6.data[int(uint(temp_%d) >> 2)] = floatBitsToUint(temp_1);
        cp_s6.data[int(uint(temp_%d + 4) >> 2)] = uint(temp_2);
        cp_s6.data[int(uint(temp_%d + 8) >> 2)] = uint(temp_3);
        cp_s6.data[int(uint(temp_9 + 0x4B05C) >> 2)] = uint(temp_4);
"""
LEAVES = HEAD + """    temp_7 = unpackUint2x32(ballotARB(temp_5 != -1)).x;
    temp_8 = unpackUint2x32(ballotARB(temp_6 != -1)).x;
""" + REC % (20, 20, 20, 20) + REC % (21, 21, 21, 21) + "}\n"


def leaf(d, n, lean, near=10.0, reach=25.0, least=0.2):
    """The shader's arithmetic: the size a leaf gets, 0 for one left out."""
    p = max(1.0 / (1.0 + lean * max(d - near, 0.0) / reach), least)
    k = (p * (1.0 + 1.0 / ol.FADE) - math.modf(n * 0.618034)[0]) * ol.FADE if p < 1.0 else 1.0
    return 0.0 if k <= 0.0 else min(k, 1.0) / math.sqrt(p) if p < 1.0 else 1.0


class Lean(unittest.TestCase):
    def test_the_word_is_where_the_runtime_puts_it(self):
        self.assertEqual(ol.LEAN, "support_buffer.o2n_more[153].z")
        self.assertIn("#define O2N_LEAN_AT 0x%Xu" % ol.LEAN_AT,
                      (Path(__file__).resolve().parents[1] / "include/o2n/gfx.h").read_text())

    def test_leaves(self):
        out, did = ol.lean(LEAVES)
        self.assertEqual(did, (("leaves", 1),))
        self.assertLess(out.index("temp_5 = -1;"), out.index("temp_7 = "))
        self.assertEqual(out.count("o2n_grow == 1.0 ? uint(temp_4)"), 2)
        with self.assertRaises(ValueError):
            ol.lean(LEAVES.replace("0x4B05C", "0x4B058", 1))

    def test_another_shader_stays(self):
        self.assertEqual(ol.lean(HEAD + "}\n"), (HEAD + "}\n", ()))

    def test_nothing_changes_at_0_or_near(self):
        for n in range(32):
            self.assertEqual(leaf(500.0, n, 0.0), 1.0)
            self.assertEqual(leaf(10.0, n, 1.0), 1.0)

    def test_the_area_stays_and_no_leaf_jumps(self):
        for d in (15, 25, 40, 80, 300):
            area = sum(leaf(d, n, 1.0) ** 2 for n in range(32)) / 32
            self.assertGreater(area, 0.75)
            self.assertLess(area, 1.25)
        for n in range(32):
            for i in range(1000, 12000):
                self.assertLess(abs(leaf(i / 100, n, 1.0) - leaf((i + 1) / 100, n, 1.0)), 0.02)


if __name__ == "__main__":
    unittest.main()
