"""Rebuilds the vertex shaders that take their ambient light from eight light probes a vertex with one
(o2n_probe.py, the probe with the largest weight), into a fix pack.

usage: o2n_vsprobe.py --work DIR --base PACK --out PACK [--keys FILE] [--uam PATH]
                      [--gfx-scratch-max N] [-j N]

--work DIR   an o2n_shbuild.py work dir: the translation, glsl/<key>.glsl(.gz) and <key>.json
--base PACK  the pack the card runs now (its shaders.fix.pack)
--out PACK   the new pack: every entry of --base, with the rebuilt shaders' in place of theirs or
             added. Write it outside the source tree; it holds game data

The raw loads left go through o2n_rawflat.py's flat helpers too. The work dir must be of the game's
profile (o2n_shbuild.py --profile): its loads are in another form without.

--keys FILE  only these keys (the first word of each line). Default: every one of the work dir

Ocarina of Time: the eight probes are 56 raw loads a vertex, 0.4 to 0.7 us a vertex on the console at
614 MHz (a depth-only vertex: 0.004). In Hyrule Field two draws took 12 ms each, one for 5 pixels.
The light changes: it goes from probe to probe over a triangle instead of over the cell.
"""
import argparse
import concurrent.futures as cf
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "host"))
import o2n_probe as op  # noqa: E402
import o2n_rawflat as rf  # noqa: E402
import o2n_shpack as sp  # noqa: E402

MAIN, BODY = "void main()", "void o2n_mesh_body()"


def one(opts, out, key):
    """(key, entry or None, why)."""
    mp = os.path.join(opts.work, "glsl", key + ".json")
    if not os.path.exists(mp):
        return key, None, "no translation"
    meta = json.load(open(mp))
    if meta.get("stage") != "vs":
        return key, None, "not a vertex shader"
    glsl = rf.read_glsl(opts.work, key)
    if not glsl or glsl.count(MAIN) != 1 or "LoadMultiRawV4" not in glsl:
        return key, None, "no raw loads"
    try:
        text, facts = op.one_probe(glsl.replace(MAIN, BODY), [], largest=True)
    except op.Refused as e:
        return key, None, "refused: %s" % e
    src, dst = os.path.join(out, "glsl", key + ".glsl"), os.path.join(out, "dksh", key + ".dksh")
    text = text.replace(BODY, MAIN)
    flat, _ = rf.flat_text(text)
    with open(src, "w") as f:
        f.write(flat or text)
    r = subprocess.run([opts.uam, "-s", "vert", "-o", dst, src], capture_output=True, text=True)
    if r.returncode != 0:
        return key, None, "uam: " + (r.stdout + r.stderr).strip().replace("\n", " | ")[:300]
    with open(dst, "rb") as f:
        return key, sp.entry(meta, f.read())[0], "%d reads left out%s" % (facts["reads left out"], ", flat" if flat else "")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", required=True)
    ap.add_argument("--base", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--keys", action="append")
    ap.add_argument("--uam", default=os.path.join(HERE, "..", "..", "external", "bin", "o2n-uam"))
    ap.add_argument("--gfx-scratch-max", type=lambda s: int(s, 0))
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 3) - 2))
    opts = ap.parse_args()
    sp.GFX_SCRATCH_MAX = opts.gfx_scratch_max
    base, _ = sp.read_pack(opts.base)
    out = os.path.join(os.path.dirname(os.path.abspath(opts.out)), "vsprobe")
    for d in ("glsl", "dksh"):
        os.makedirs(os.path.join(out, d), exist_ok=True)
    with cf.ThreadPoolExecutor(opts.j) as ex:
        res = list(ex.map(lambda k: one(opts, out, k), rf.keys_of(opts)))
    entries, n = dict(base), 0
    with open(os.path.join(out, "results.tsv"), "w") as f:
        for key, e, why in res:
            f.write("%s\t%s\n" % (key, why))
            if e is not None:
                entries[key] = e
                n += 1
            elif why.startswith(("uam", "refused")):
                print("%s kept: %s" % (key, why))
    keys = sorted(entries, key=lambda k: int(k, 16))
    sp.write_part(opts.out, keys, [entries[k] for k in keys])
    print("rebuilt %d vertex shaders; %s: %d entries" % (n, opts.out, len(keys)))


if __name__ == "__main__":
    main()
