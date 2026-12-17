"""Rebuilds Ocarina of Time's plant compute shaders with the wind's clock at one value, into a fix pack.

usage: o2n_stillwind.py --work DIR --base PACK --out PACK [--uam PATH] [--gfx-scratch-max N]

The plants are bent by compute shaders (ApplicationPackage, SHAB@0xfe3000) whose waves all run on
one number, y of row 7 of uniform buffer 3: the wind's phase from 0 to 1. The same row
holds the wind's strength (x) and direction (z, w), which change with the place and the weather:
with the clock alone fixed, plants still leaned to and fro. With no wind they stand still; their place, size, distance and the test for what is in
sight do not read it. The work dir must be of the game's profile (o2n_shbuild.py --profile) and may
hold only these shaders. Write the pack outside the source tree; it holds game data.
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "host"))
import o2n_rawflat as rf  # noqa: E402
import o2n_shpack as sp  # noqa: E402

KEYS = """510c344f1b4e4e55 58f47abfa0a84773 5a2e37058f21c8a5 60dd0e6eac91f712 83df46a0b1b379b4
88ad7608996cac4a 92247831f700213f cee08c634ef1f343 e855420a39e60874 ef4bdc971d323ee0""".split()
CLOCK = "cp_c3.data[7].y"
STILL = {CLOCK: "0.37", "cp_c3.data[7].x": "0.0", "cp_c3.data[7].z": "0.0", "cp_c3.data[7].w": "0.0"}


def still(glsl):
    """(the shader with the clock at one value and no wind, how many reads of the clock)."""
    n = glsl.count(CLOCK)
    for what, value in STILL.items():
        glsl = glsl.replace(what, value)
    return glsl, n


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", required=True)
    ap.add_argument("--base", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--uam", default=os.path.join(HERE, "..", "..", "external", "bin", "o2n-uam"))
    ap.add_argument("--gfx-scratch-max", type=lambda s: int(s, 0))
    opts = ap.parse_args()
    sp.GFX_SCRATCH_MAX = opts.gfx_scratch_max
    entries, _ = sp.read_pack(opts.base)
    out = os.path.join(os.path.dirname(os.path.abspath(opts.out)), "stillwind")
    os.makedirs(out, exist_ok=True)
    for key in KEYS:
        glsl = rf.read_glsl(opts.work, key)
        if glsl is None:
            sys.exit("%s: not in the work dir" % key)
        text, n = still(glsl)
        if not n:
            sys.exit("%s: does not read the clock" % key)
        src, dst = os.path.join(out, key + ".glsl"), os.path.join(out, key + ".dksh")
        with open(src, "w") as f:
            f.write(text)
        r = subprocess.run([opts.uam, "-s", "comp", "-o", dst, src], capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit("%s: uam: %s" % (key, (r.stdout + r.stderr)[:400]))
        with open(os.path.join(opts.work, "glsl", key + ".json")) as m, open(dst, "rb") as f:
            entries[key] = sp.entry(json.load(m), f.read())[0]
        print("%s: %d reads of the clock" % (key, n))
    keys = sorted(entries, key=lambda k: int(k, 16))
    sp.write_part(opts.out, keys, [entries[k] for k in keys])
    print("%s: %d entries" % (opts.out, len(keys)))


if __name__ == "__main__":
    main()
