"""Rebuilds Ocarina of Time's vertex shaders so that what lies past a distance is not drawn, into a fix pack.

usage: o2n_farcut.py --work DIR --base PACK --out PACK --at D [--uam PATH]

The vertex shaders of the ground (TerrainGround) and of the models' depth pass end with the same product by
the projection, whose w is the distance ahead of the camera. A vertex past D gets a depth 10,000 times its
w, out of the clip volume whichever way the game's depth runs: a triangle with all of them there has no
pixels, and one across the line is clipped right at its nearer vertices. (Moving them below the picture
instead left walls hanging from the line, with depth and no colour.) The cut is by vertex because a piece
of the map can be larger than D: by its centre (the row Hide far models) near ground went and mountains
stayed.
Of the models only the depth pass is cut. The game counts each piece's samples there and draws its colour
only if some passed, so what is past D costs no colour draw; and colour is drawn where the depth is equal,
so nothing else of it shows. Passes that look straight down (w is 1) are not changed.
Shaders whose module comes out larger than 64 KiB are left as they are. The work dir must be of the game's
profile (o2n_shbuild.py --profile) and hold only the shaders to cut. Write the pack outside the source tree;
it holds game data.
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "host"))
import o2n_rawflat as rf  # noqa: E402
import o2n_shpack as sp  # noqa: E402

LAST = re.compile(r"\n( +)gl_Position\.w = [^;]*vp_c3\.data\[10\]\.z[^;]* \+ vp_c3\.data\[10\]\.w;")
MOST = 64 << 10


def cut(glsl, at):
    """The shader with its vertices past at out of the clip volume; None when it has no such product."""
    if len(LAST.findall(glsl)) != 1:
        return None
    code = ("\n    if (gl_Position.w > %r)\n    {\n        gl_Position.z = 10000.0 * gl_Position.w;\n    }"
            % float(at))
    return LAST.sub(lambda m: m.group(0) + code, glsl)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", required=True)
    ap.add_argument("--base", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--at", type=float, required=True)
    ap.add_argument("--uam", default=os.path.join(HERE, "..", "..", "external", "bin", "o2n-uam"))
    opts = ap.parse_args()
    out = os.path.join(os.path.dirname(os.path.abspath(opts.out)), "farcut")
    os.makedirs(out, exist_ok=True)
    entries, _ = sp.read_pack(opts.base)
    n = 0
    for meta in sorted(glob.glob(os.path.join(opts.work, "glsl", "*.json"))):
        key = os.path.basename(meta)[:-5]
        with open(meta) as m:
            res = json.load(m)
        glsl = cut(rf.read_glsl(opts.work, key), opts.at)
        if glsl is None:
            continue
        src, dst = os.path.join(out, key + ".glsl"), os.path.join(out, key + ".dksh")
        with open(src, "w") as f:
            f.write(glsl)
        r = subprocess.run([opts.uam, "-s", "vert", "-o", dst, src], capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit("uam: %s: %s" % (key, (r.stdout + r.stderr)[:600]))
        with open(dst, "rb") as f:
            code = f.read()
        if len(code) > MOST:
            print("%s: left as it is (%d bytes)" % (key, len(code)))
            continue
        entries[key] = sp.entry(res, code)[0]
        n += 1
    if not n:
        sys.exit("no shader to cut in the work dir")
    keys = sorted(entries, key=lambda k: int(k, 16))
    sp.write_part(opts.out, keys, [entries[k] for k in keys])
    print("%s: %d entries, %d of them cut at %g" % (opts.out, len(keys), n, opts.at))


if __name__ == "__main__":
    main()
