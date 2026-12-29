"""Rebuilds Ocarina of Time's plant compute shaders so that the plants stand still, into a fix pack.

usage: o2n_stillwind.py --work DIR --base PACK --out PACK [--far F] [--keep K] [--leaves L] [--uam PATH] [--gfx-scratch-max N]

The plants are bent by compute shaders (ApplicationPackage). About 130 of them have the
wind's waves, and which ones run depends on the place, so every shader of the work dir is looked at
(translate all of ApplicationPackage's) and those with the waves' formula are rebuilt. What moves a plant:
- row 7 of uniform buffer 3: the wind's strength (x), phase (y) and direction (z, w);
- a texture around the camera with the push of things that pass (x, y) and its height (w).
Phase and direction are set to one value, strength and push to 0. --far F multiplies the distance up to
which plants are drawn (w of row 16); they fade out over the last 10 units as before. --keep K (0 to 1) leaves
only that part of the grass blades in the lists the mesh shaders draw: the shaders that write them hash
each blade's place in the world, so the same ones stay wherever the camera is. --leaves L (0 to 1) leaves
that part of the trees' leaf clusters 35 units away and half as many at 120, all of them up to 8; those
that stay are larger, so that the tree keeps its mass, and one that goes shrinks first. Which ones go
depends on their number in the tree only. The work dir
must be of the game's profile (o2n_shbuild.py --profile). Write the pack outside the source tree; it
holds game data.
"""
import argparse
import concurrent.futures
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

WAVES = "403.677948"  # the waves' speed: only the plants' shaders have it
CLOCK = "cp_c3.data[7].y"
STILL = {CLOCK: "0.37", "cp_c3.data[7].x": "0.0", "cp_c3.data[7].z": "0.0", "cp_c3.data[7].w": "0.0"}
PUSH = re.compile(r"( = textureLod\(cp_t_tcb_8, [^;]*, 0\.0\)\.xyw);")
FAR = "cp_c3.data[16].w"


# The grass lists' last step: M holds -1 for a blade that is drawn, then two ballots sort the blades into
# the two lists.
DRAWN = re.compile(r"unpackUint2x32\(ballotARB\(\(\((temp_\d+) & \((temp_\d+) \? -1 : 0\)\) != 0\)\)\)\.x;\n"
                   r"\s*temp_\d+ = unpackUint2x32\(ballotARB\(\(\(\(!\2 \? -1 : 0\) & \1\) != 0\)\)\)\.x;")
HASH = re.compile(r"\n\s*(temp_\d+) = ([^;\n]*) \* 0xBB40E64D;")
CLUSTER = re.compile(r"\(floatBitsToInt\(\(temp_\d+ \+ temp_\d+\) \*")  # the clump's hash, not the blade's


def thin(glsl, keep):
    """(the shader with part of the blades, whether it is one of those that write the lists)."""
    m = DRAWN.search(glsl)
    if keep >= 1.0 or not m or WAVES not in glsl:
        return glsl, False
    blade = [h.group(1) for h in HASH.finditer(glsl) if not CLUSTER.match(h.group(2))]
    if len(blade) != 1:
        raise ValueError("%d hashes of a blade's place" % len(blade))
    last = re.compile(r"(\n\s*%s = )([^;\n]*);" % m.group(1))
    if len(last.findall(glsl)) != 1:
        raise ValueError("the blades' mask is set in more than one place")
    # Other bits than the game's own four uses of the hash.
    mine = "(uint(%s) * 0x9E3779B1u >> 24) < %du" % (blade[0], round(keep * 256))
    return last.sub(lambda g: "%s%s ? (%s) : 0;" % (g.group(1), mine, g.group(2)), glsl), True



# The leaf clusters' record, one invocation each: its slot comes from an atomicAdd, then place and size are
# written. Every list (camera, near, shadows) names the record, so a cluster without one is drawn nowhere.
SLOT = re.compile(r"\n    temp_\d+ = unpackUint2x32\(ballotARB\(true\)\)\.x;"
                  r"(?=(?:(?!atomicAdd).)*atomicAdd\(cp_s\d+\.data\[int\(floatBitsToUint\(cp_c1\.data\[0\]\.z\) >> 2\)\]"
                  r"(?:(?!atomicAdd).)*\+ 0x173060\))", re.S)
PLACE = re.compile(r"(temp_\d+) = temp_\d+ \+ 0x173070;")
SIZES = re.compile(r"(\+ 0x1730[89]C\) >> 2\)\] = )(floatBitsToUint|uint)\((temp_\d+)\);")


def real(how, name):
    """What is written as a float: some shaders hold its bits in an integer."""
    return name if how == "floatBitsToUint" else "intBitsToFloat(%s)" % name


# Some of these shaders take their leaves from a list the GPU fills in parallel (atomicAdd): 4 or 8 invocations
# an entry of two words, the plant and the leaf's number in it. The entries' order changes from frame to frame.
LISTED = re.compile(r"(temp_\d+) = \(\(int\(gl_WorkGroupID\.x\) << 1\) \+ \(int\(floatBitsToUint\((temp_\d+)\) >> 5\)\) << (\d)\)"
                    r" \+ \(int\(\(uint\(floatBitsToInt\(\2\) & 31\)\) >> (\d)\)\);")


def leaf_number(glsl):
    """What a leaf is chosen by: the same number in every frame, or far leaves come and go."""
    m = LISTED.search(glsl)
    one = re.search(r"\n *(temp_\d+) = [^\n]*\(int\(gl_WorkGroupID\.x\) << 5\)[^\n]*;", glsl)
    if not m and one:  # an invocation a plant, from a list of one word each
        plant = re.search(r"(temp_\d+) = uintBitsToFloat\(cp_s\d+\.data\[int\(uint\(\(temp_\d+ << 2\) \+ (?:64|0x[0-9A-F]+)\) >> 2\)\]\);"
                          r"\n *temp_\d+ = floatBitsToInt\(\1\) > -1;", glsl[one.start():])
        if not plant:
            raise ValueError("the plants' list is not read as expected")
        return "floatBitsToUint(%s) & 1023u" % plant.group(1)
    if not m:
        return "gl_LocalInvocationID.x & 31u"  # a whole subgroup is one plant: the invocation is the leaf
    at = re.search(r"(temp_\d+) = %s << 3;" % m.group(1), glsl)
    leaf = at and re.search(r"(temp_\d+) = uintBitsToFloat\(cp_s\d+\.data\[int\(uint\(%s \+ 20\) >> 2\)\]\);" % at.group(1), glsl)
    if not leaf or int(m.group(3)) + int(m.group(4)) != 5:
        raise ValueError("the leaves' list is not read as expected")
    return "(floatBitsToUint(%s) << %s | gl_LocalInvocationID.x & %du) & 1023u" % (leaf.group(1), m.group(4), (1 << int(m.group(4))) - 1)


def fewer_leaves(glsl, part):
    """(the shader with fewer and larger leaf clusters far away, whether it writes their records)."""
    slots = list(SLOT.finditer(glsl))
    if part >= 1.0 or not slots or WAVES not in glsl:
        return glsl, False
    tail = glsl[slots[-1].start():]
    place = PLACE.findall(tail)
    if len(slots) != 1 or len(place) != 1 or len(SIZES.findall(tail)) != 2:
        raise ValueError("the leaf clusters' record is not written as expected")
    at = []
    for off in ("", " + 4", " + 8"):
        v = re.findall(r"data\[int\(uint\(%s%s\) >> 2\)\] = (floatBitsToUint|uint)\((temp_\d+)\);" % (place[0], re.escape(off)), tail)
        if len(v) != 1:
            raise ValueError("the leaf cluster's place is not written as expected")
        at.append(real(*v[0]))
    mine = """
    float o2n_far = distance(vec3(%s, %s, %s), cp_c3.data[4].xyz);
    float o2n_part = mix(mix(1.17, %r, clamp((o2n_far - 8.0) / 27.0, 0.0, 1.0)), %r, clamp((o2n_far - 35.0) / 85.0, 0.0, 1.0));
    float o2n_stay = (o2n_part - fract(float(%s) * 0.618034)) * 6.0;
    if (o2n_stay <= 0.0)
    {
        return;
    }
    float o2n_size = min(o2n_stay, 1.0) * inversesqrt(min(o2n_part, 1.0));""" % (*at, part, part / 2, leaf_number(glsl))
    tail = SIZES.sub(lambda m: "%sfloatBitsToUint(%s * o2n_size);" % (m.group(1), real(m.group(2), m.group(3))), tail)
    return glsl[:slots[-1].start()] + mine + tail, True


def still(glsl, far=1.0):
    """(the shader with no wind and no push, reads of the clock, reads of the push, of the distance)."""
    if WAVES not in glsl:
        return glsl, 0, 0, 0
    n = glsl.count(CLOCK)
    for what, value in STILL.items():
        glsl = glsl.replace(what, value)
    glsl, push = PUSH.subn(r"\1 * vec3(0.0, 0.0, 1.0);", glsl)
    dist = glsl.count(FAR) if far != 1.0 else 0
    if dist:
        glsl = glsl.replace(FAR, "(%s * %s)" % (FAR, repr(float(far))))
    return glsl, n, push, dist


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", required=True)
    ap.add_argument("--base", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--uam", default=os.path.join(HERE, "..", "..", "external", "bin", "o2n-uam"))
    ap.add_argument("--far", type=float, default=1.0)
    ap.add_argument("--keep", type=float, default=1.0)
    ap.add_argument("--leaves", type=float, default=1.0)
    ap.add_argument("--gfx-scratch-max", type=lambda s: int(s, 0))
    opts = ap.parse_args()
    sp.GFX_SCRATCH_MAX = opts.gfx_scratch_max
    entries, _ = sp.read_pack(opts.base)
    out = os.path.join(os.path.dirname(os.path.abspath(opts.out)), "stillwind")
    os.makedirs(out, exist_ok=True)
    def build(key):
        text, n, push, dist = still(rf.read_glsl(opts.work, key), opts.far)
        if not n:
            return None
        text, thinned = thin(text, opts.keep)
        text, fewer = fewer_leaves(text, opts.leaves)
        src, dst = os.path.join(out, key + ".glsl"), os.path.join(out, key + ".dksh")
        with open(src, "w") as f:
            f.write(text)
        r = subprocess.run([opts.uam, "-s", "comp", "-o", dst, src], capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit("%s: uam: %s" % (key, (r.stdout + r.stderr)[:400]))
        with open(os.path.join(opts.work, "glsl", key + ".json")) as m, open(dst, "rb") as f:
            return key, sp.entry(json.load(m), f.read())[0], n, push, dist, thinned, fewer

    work = sorted({f[:16] for f in os.listdir(os.path.join(opts.work, "glsl")) if f.endswith(".json")})
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        done = [d for d in pool.map(build, work) if d]
    for key, entry, n, push, dist, thinned, fewer in done:
        entries[key] = entry
        print("%s: %d reads of the clock, %d of the push, %d of the distance%s" % (key, n, push, dist, "; blades left out" if thinned else "; fewer leaves" if fewer else ""))
    if not done:
        sys.exit("no shader with the waves in the work dir")
    keys = sorted(entries, key=lambda k: int(k, 16))
    sp.write_part(opts.out, keys, [entries[k] for k in keys])
    print("%s: %d entries" % (opts.out, len(keys)))


if __name__ == "__main__":
    main()
