"""The texture diet's --drawn mode takes out what texture_size leaves out, no more."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools/romfs-prep'))
import diet_build as db  # noqa: E402


def tex(w, h, mips=8, fmt=0x2001, tdim=1, layers=1, depth=1, name='Rock_Alb'):
    return dict(w=w, h=h, mips=mips, fmt=fmt, tdim=tdim, layers=layers, depth=depth, name=name)


def test_cut():
    assert db.decide_drawn(tex(1024, 1024), 128)[:2] == (3, 'mip')
    assert db.decide_drawn(tex(1024, 128), 128)[0] == 1   # 8:1 keeps 512
    assert db.decide_drawn(tex(1024, 1024, mips=2), 128)[0] == 1  # one level stays
    assert db.decide_drawn(tex(128, 128), 128)[0] == 0


def test_left_alone():
    for t in (tex(1024, 1024, mips=1), tex(1024, 1024, layers=8, tdim=5), tex(1024, 1024, tdim=3, layers=6),
              tex(1024, 1024, name='Flag_Vpo'), tex(1024, 1024, fmt=0x2005)):
        assert db.decide_drawn(t, 128)[0] == 0
