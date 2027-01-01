"""tools/shaders/o2n_sink.py: a value read only after the light loop moves below it; one the loop reads stays."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "shaders"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import o2n_sink  # noqa: E402
from test_carry import LOOP  # noqa: E402

TEXT = (LOOP % "0").replace("    temp_13 = false;", "    temp_20 = in_attr1.x * 2.0;\n    temp_21 = in_attr1.y * 3.0;\n    temp_13 = false;", 1)
TEXT = TEXT.replace("    precise float temp_1;", "    precise float temp_20;\n    precise float temp_21;\n    precise float temp_1;", 1)
TEXT = TEXT.replace("temp_5 = in_attr0.x;", "temp_5 = in_attr0.x + temp_21;").replace("out_attr0.x = temp_7;", "out_attr0.x = temp_7 + temp_20;")


class Sink(unittest.TestCase):
    def test_moves_only_what_the_end_reads(self):
        out, n = o2n_sink.sink(TEXT, 3)
        self.assertTrue(n)
        self.assertGreater(out.index("temp_20 = in_attr1.x"), out.index("while (true)"))
        self.assertLess(out.index("temp_21 = in_attr1.y"), out.index("while (true)"))
        self.assertTrue(o2n_sink.same(TEXT, out))

    def test_the_proof_sees_a_lost_value(self):
        out, _ = o2n_sink.sink(TEXT, 3)
        self.assertFalse(o2n_sink.same(TEXT, out.replace("    temp_20 = in_attr1.x * 2.0;\n", "")))


if __name__ == "__main__":
    unittest.main()
