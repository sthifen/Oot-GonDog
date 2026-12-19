"""Rebuilds Ocarina of Time's fog composite with a haze over what is far, into a fix pack.

usage: o2n_farfog.py --work DIR --base PACK --out PACK [--near N] [--full F] [--most M] [--wall]
                     [--uam PATH]

The composite (888c1068ac8f7043, a pixel shader over the whole scene) has each pixel's distance and the
colour the game's own fog takes in its direction. The haze goes from 0 at N to M (0 to 1) at F, in the
game's units, with that colour; the sky is left as it is. It covers the place where far pieces come and
go.

With --wall the haze is a wall of fog instead, for a short drawing distance (o2n_farcut.py): nothing is
left to see past F. Its colour is a pale white from the game's own sky haze texture, half the mean over
all directions and half this pixel's, so it glows towards the sun and follows the hour: the game's fog
colour is dimmed by shadow, so far rocks in shade came out black. What is near keeps its own colours.
It is a low bank: whole up to some 8 degrees over the horizon, then thinner, over the land and the sky
alike. The place where the land ends cannot be told from the sky, and mountains come out of it with no
straight cut under them.

The work dir must be of the game's profile (o2n_shbuild.py --profile). Write the pack outside the
source tree; it holds game data.
"""
import argparse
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

KEY = "888c1068ac8f7043"
DIST = re.compile(r"(temp_\d+) = sqrt\(fma\((temp_\d+), \2, fma\(\2 \* (temp_\d+), \2 \* \3,")
BRANCH = "        if (!(0.0 != fp_c4.data[101].z))\n        {\n"
SKY = re.compile(r"\n( +)(temp_\d+) = texture\(fp_t_tcb_12, [^;]*\)\.xyz;")
MIX = re.compile(r"\n( +)(temp_\d+) = fma\(\(-\((temp_\d+)\)\) \+ (temp_\d+), (temp_\d+), \3\);"
                 r"\n +(temp_\d+) = fma\(\(-\((temp_\d+)\)\) \+ (temp_\d+), \5, \7\);"
                 r"\n +(temp_\d+) = fma\(\(-\((temp_\d+)\)\) \+ (temp_\d+), \5, \10\);")


def haze(glsl, near, full, most):
    """The composite with the haze after its own fog; ValueError when it is not the one known."""
    dist, mix = DIST.findall(glsl), MIX.findall(glsl)
    if len(dist) != 1 or len(mix) != 1 or glsl.count(BRANCH) != 1 or len(SKY.findall(glsl)) != 2:
        raise ValueError("not the fog composite this tool knows")
    r, g, b = mix[0][1], mix[0][5], mix[0][8]
    cr, cg, cb = mix[0][3], mix[0][7], mix[0][10]
    # The first branch's colour is already dimmed by its amount: its sky colour instead.
    at = glsl.index(BRANCH)
    glsl = glsl[:at] + "        vec3 o2n_sky = vec3(-1.0);\n" + glsl[at:]
    glsl = SKY.sub(lambda m: "%s\n%so2n_sky = %s;" % (m.group(0), m.group(1), m.group(2)), glsl, count=1)
    code = ("\n        o2n_sky = o2n_sky.x < 0.0 ? vec3(%s, %s, %s) : o2n_sky;"
            "\n        float o2n_far = clamp((%s - %r) * %r, 0.0, 1.0);"
            "\n        o2n_far = o2n_far * (2.0 - o2n_far) * %r;"
            "\n        %s = mix(%s, o2n_sky.x, o2n_far);"
            "\n        %s = mix(%s, o2n_sky.y, o2n_far);"
            "\n        %s = mix(%s, o2n_sky.z, o2n_far);"
            % (cr, cg, cb, dist[0][0], float(near), 1.0 / (full - near), float(most), r, r, g, g, b, b))
    return MIX.sub(lambda m: m.group(0) + code, glsl)


HEAD = "    temp_102 = temp_29;\n    temp_103 = temp_30;\n    temp_104 = temp_31;\n"
NAMES = ("temp_1 = in_attr1.y;", "temp_0 = in_attr1.x;", "temp_27 = !(!(temp_3 <= 0.999899983));",
         "temp_9 = fma(temp_3, fp_c3.data[158].z, fp_c3.data[157].x);")
WALL = """    {
        vec2 o2n_p = (vec2(temp_0, temp_1) * 2.0 - 1.0) * fp_c3.data[17].xy;
        float o2n_l = sqrt(dot(o2n_p, o2n_p) + 1.0);
        float o2n_up = (o2n_p.x * fp_c3.data[0].y - o2n_p.y * fp_c3.data[1].y - fp_c3.data[2].y) / o2n_l;
        bool o2n_b = 0.0 != fp_c4.data[101].z;
        float o2n_v = 0.5 + 0.5 * (o2n_b ? exp2(-fp_c4.data[102].y) : clamp(fp_c4.data[102].w, 0.0, 1.0));
        vec3 o2n_c = textureLod(fp_t_tcb_12, vec2(0.2, o2n_v), 0.0).xyz
                   + textureLod(fp_t_tcb_12, vec2(0.4, o2n_v), 0.0).xyz
                   + textureLod(fp_t_tcb_12, vec2(0.6, o2n_v), 0.0).xyz
                   + textureLod(fp_t_tcb_12, vec2(0.8, o2n_v), 0.0).xyz;
        vec3 o2n_s = vec3(dot(fp_c4.data[94].xyz, fp_c3.data[0].xyz), dot(fp_c4.data[94].xyz, fp_c3.data[1].xyz),
                          dot(fp_c4.data[94].xyz, fp_c3.data[2].xyz));
        float o2n_t = clamp(0.5 - 0.5 * (o2n_s.x * o2n_p.x - o2n_s.y * o2n_p.y - o2n_s.z) / o2n_l, 0.0, 1.0);
        float o2n_u = 1.0 - sqrt(1.0 - o2n_t)
                    * 0.636619747 * (((-0.0187292993 * o2n_t + 0.0742609948) * o2n_t - 0.212114394) * o2n_t + 1.57072878);
        o2n_c = o2n_c * 0.125 + textureLod(fp_t_tcb_12, vec2(o2n_u, o2n_v), 0.0).xyz * 0.5;
        o2n_c = clamp(o2n_c * (o2n_b ? 1.333333 : 1.0), 0.0, 4.0);
        o2n_c = mix(o2n_c, vec3(dot(o2n_c, vec3(0.2989, 0.5866, 0.1145))), 0.45) * 0.9;
        float o2n_h = 1.0 - 0.7 * smoothstep(0.14, 0.42, o2n_up);
        float o2n_a = temp_27 ? smoothstep(NEAR, FULL, abs(temp_9) * o2n_l) * o2n_h : o2n_h;
        o2n_a *= MOST;
        float o2n_g = dot(vec3(temp_102, temp_103, temp_104), vec3(0.2989, 0.5866, 0.1145));
        float o2n_d = 0.3 * o2n_a;
        temp_102 = mix(temp_102, o2n_g, o2n_d);
        temp_103 = mix(temp_103, o2n_g, o2n_d);
        temp_104 = mix(temp_104, o2n_g, o2n_d);
        temp_102 = mix(temp_102, o2n_c.x, o2n_a);
        temp_103 = mix(temp_103, o2n_c.y, o2n_a);
        temp_104 = mix(temp_104, o2n_c.z, o2n_a);
    }
"""


def wall(glsl, near, full, most):
    """The composite with a wall of fog after its own; ValueError when it is not the one known."""
    if glsl.count(HEAD) != 1 or any(glsl.count(n) != 1 for n in NAMES):
        raise ValueError("not the fog composite this tool knows")
    code = WALL.replace("NEAR", repr(float(near))).replace("FULL", repr(float(full)))
    return glsl.replace(HEAD, HEAD + code.replace("MOST", repr(float(most))))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", required=True)
    ap.add_argument("--base", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--near", type=float, default=120.0)
    ap.add_argument("--full", type=float, default=400.0)
    ap.add_argument("--most", type=float, default=0.8)
    ap.add_argument("--wall", action="store_true")
    ap.add_argument("--uam", default=os.path.join(HERE, "..", "..", "external", "bin", "o2n-uam"))
    opts = ap.parse_args()
    if not 0.0 <= opts.near < opts.full or not 0.0 <= opts.most <= 1.0:
        sys.exit("--near must be under --full, --most from 0 to 1")
    out = os.path.join(os.path.dirname(os.path.abspath(opts.out)), "farfog")
    os.makedirs(out, exist_ok=True)
    src, dst = os.path.join(out, KEY + ".glsl"), os.path.join(out, KEY + ".dksh")
    with open(src, "w") as f:
        f.write((wall if opts.wall else haze)(rf.read_glsl(opts.work, KEY), opts.near, opts.full, opts.most))
    r = subprocess.run([opts.uam, "-s", "frag", "-o", dst, src], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("uam: %s" % (r.stdout + r.stderr)[:600])
    entries, _ = sp.read_pack(opts.base)
    with open(os.path.join(opts.work, "glsl", KEY + ".json")) as m, open(dst, "rb") as f:
        entries[KEY] = sp.entry(json.load(m), f.read())[0]
    keys = sorted(entries, key=lambda k: int(k, 16))
    sp.write_part(opts.out, keys, [entries[k] for k in keys])
    print("%s: %d entries" % (opts.out, len(keys)))


if __name__ == "__main__":
    main()
