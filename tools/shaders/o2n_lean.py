"""Ocarina of Time's plants with fewer and larger leaves far away, switched while the game runs.

Every plant is drawn from a list: compute shaders write a record for each blade of grass, leaf and piece of
stem, and the depth, colour and shadow passes all read it. Leaving a record out here leaves it out of all of
them, so no pass draws what another lacks, and the mesh shaders run fewer workgroups.

The part that stays is 1 / (1 + lean * (d - near) / reach) at d units from the camera, never under a floor:
all of them up to near. Leaves that stay grow so that their area adds up to the same (Cook et al. 2007,
"Stochastic simplification of aggregate detail"); one that goes shrinks first. Which ones go depends on the
leaf's number in its plant, or on the blade's place, never on the frame.

lean is a word of the support buffer (O2N_LEAN_AT, o2n/gfx.h) the menu sets: 0, which is also what a runtime
without the option leaves there, draws the same records with the same bits as before.
"""
import re

from o2n_stillwind import leaf_number

LEAN_AT = 0xF08
_UNIFORM = re.compile(r"(uniform _support_buffer\n\{.*?\n    int tfe_vertex_count;\n)(\} support_buffer;\n)", re.S)
_TFE_END = 0x570  # where the declared members end (std140)
LEAN = "support_buffer.o2n_more[%d].%s" % ((LEAN_AT - _TFE_END) // 16, "xyzw"[LEAN_AT % 16 // 4])

GOLDEN = "fract(float(%s) * 0.618034)"  # of the leaf, not of its place in a list: o2n_stillwind.leaf_number
FADE = 8.0  # one part in this many of the leaves is on its way out at a time


def _declare(text):
    """The support buffer's declaration with the word in it, and the functions behind it."""
    out, n = _UNIFORM.subn(lambda m: m[1] + "    precise vec4 o2n_more[%d];\n" % ((LEAN_AT - _TFE_END) // 16 + 1) + m[2] + """
// tools/shaders/o2n_lean.py
float o2n_part(vec3 at, vec3 eye, float near, float reach, float least)
{
    return max(1.0 / (1.0 + %s * max(distance(at, eye) - near, 0.0) / reach), least);
}
""" % LEAN, text)
    if n != 1:
        raise ValueError("no support buffer")
    return out


def _real(how, name):
    return name if how == "floatBitsToUint" else "intBitsToFloat(%s)" % name


def _place(tail, base):
    """The three values a record's place is written from; base: the pattern of its address' temp."""
    m = re.search(r"\n\s*(temp_\d+) = temp_\d+ \+ %s;" % base, tail)
    if not m:
        raise ValueError("no record")
    at = []
    for off in ("", " + 4", " + 8"):
        w = re.search(r"cp_s\d+\.data\[int\(uint\(%s%s\) >> 2\)\] = (floatBitsToUint|uint)\((temp_\d+)\);"
                      % (m[1], re.escape(off)), tail[m.start():])
        if not w:
            raise ValueError("the record's place is not written as expected")
        at.append(_real(w[1], w[2]))
    return "vec3(%s, %s, %s)" % tuple(at)


EYE = "cp_c3.data[4].xyz"
_VOTE = re.compile(r"\n( *)temp_\d+ = unpackUint2x32\(ballotARB\((temp_\d+) != -1\)\)\.x;"
                   r"\n *temp_\d+ = unpackUint2x32\(ballotARB\((temp_\d+) != -1\)\)\.x;")
_SIZE = re.compile(r"(\+ 0x4B05C\) >> 2\)\] = )(floatBitsToUint|uint)\((temp_\d+)\);")


def leaves(text, near=10.0, reach=25.0, least=0.2):
    """(the shader, votes changed): the leaf cards' lists (0x4B04C on, 64 bytes a leaf)."""
    if "0x4B05C" not in text:
        return text, 0
    votes = list(_VOTE.finditer(text))
    sizes = len(_SIZE.findall(text))
    if not votes or sizes != 2 * len(votes):
        raise ValueError("%d votes, %d sizes" % (len(votes), sizes))
    out, last = [], 0
    for i, m in enumerate(votes):
        end = votes[i + 1].start() if i + 1 < len(votes) else len(text)
        pad, tail = m[1], text[m.start():end]
        if len(_SIZE.findall(tail)) != 2:
            raise ValueError("a vote without its two records")
        out.append(_SIZE.sub(_grow, text[last:m.start()]) if i else text[:m.start()])
        out.append(("\n{0}o2n_p = o2n_part(%s, %s, %r, %r, %r);"
                    "\n{0}o2n_k = o2n_p < 1.0 ? (o2n_p * %r - %s) * %r : 1.0;"
                    "\n{0}o2n_grow = o2n_p < 1.0 ? clamp(o2n_k, 0.0, 1.0) * inversesqrt(o2n_p) : 1.0;"
                    "\n{0}if (o2n_k <= 0.0)\n{0}{{\n{0}    {1} = -1;\n{0}    {2} = -1;\n{0}}}"
                    % (_place(tail, "0x4B050"), EYE, near, reach, least, 1.0 + 1.0 / FADE, GOLDEN % leaf_number(text), FADE)).format(pad, m[2], m[3]))
        last = m.start()
    out.append(_SIZE.sub(_grow, text[last:]))
    return "".join(out), len(votes)


def _grow(m):
    # As it was, bit for bit, at 1.
    return "%so2n_grow == 1.0 ? %s(%s) : floatBitsToUint(%s * o2n_grow);" % (m[1], m[2], m[3], _real(m[2], m[3]))


_STEM = re.compile(r"\n( *)if \(([^\n]*)\)\n\1\{\n(?:\1    (?!if|atomic)[^\n]*\n)*?"
                   r"\1    (temp_\d+) = unpackUint2x32\(ballotARB\(true\)\)\.x;\n")
_STEM_ADD = "atomicAdd(cp_s"


def stems(text, near=10.0, reach=25.0, least=0.2):
    """(the shader, lists changed): the stems' list (0x50040 on, 48 bytes a piece). A piece whose neighbour is
    not in the list ends by itself, as at the edge of the picture."""
    if not re.search(r"temp_\d+ \+ 0x50050;", text):
        return text, 0
    rec = re.search(r"\n *temp_\d+ = temp_\d+ \+ 0x50050;", text).start()
    adds = [m.start() for m in re.finditer(r"atomicAdd\(cp_s\d+\.data\[int\(floatBitsToUint\(cp_c1\.data\[0\]\.x\) >> 2\)\]", text)
            if m.start() < rec]
    guards = [m for m in _STEM.finditer(text) if adds and m.start() < adds[-1]]
    if not guards or text.count("temp_", guards[-1].end(), adds[-1]) > 200:
        raise ValueError("no test before the stems' count")
    m = guards[-1]
    mine = ("\n{0}o2n_p = o2n_part(%s, %s, %r, %r, %r);\n{0}if ((%s) && (o2n_p >= 1.0 || o2n_p > %s))\n"
            % (_place(text[m.start():], "0x50050"), EYE, near, reach, least, m[2], GOLDEN % leaf_number(text))).format(m[1])
    head = "\n%sif (%s)\n" % (m[1], m[2])
    return text[:m.start()] + mine + text[m.start() + len(head):], 1


_BLADE = re.compile(r"\n( *)(temp_\d+) = \(uint\((temp_\d+)\) \* 0x9E3779B1u >> 24\) < (\d+)u \? \(")


def blades(text, near=18.0, reach=40.0, least=0.45):
    """(the shader, tests changed): the grass lists, after o2n_stillwind.py's --keep."""
    m = _BLADE.search(text)
    if not m:
        return text, 0
    tail = text[m.start():]
    at = set(re.findall(r"\+ 44\) >> 2\)\] = floatBitsToUint\((temp_\d+)\);", tail))
    place = re.search(r"\n\s*(temp_\d+) = temp_\d+ \+ 32;", tail)
    if len(at) != 1 or not place:
        raise ValueError("the blades' record is not written as expected")
    xyz = [re.search(r"\(uint\(%s%s\) >> 2\)\] = floatBitsToUint\((temp_\d+)\);" % (place[1], re.escape(o)), tail)[1]
           for o in ("", " + 4", " + 8")]
    tall = at.pop()
    new = ("\n{0}o2n_p = o2n_part(vec3(%s, %s, %s), %s, %r, %r, %r);"
           "\n{0}o2n_k = min(o2n_p * %d.0, %s.0) - float(uint(%s) * 0x9E3779B1u >> 24);"
           "\n{0}o2n_grow = o2n_p < 1.0 ? clamp(o2n_k * 0.25, 0.0, 1.0) * min(inversesqrt(o2n_p), 1.2) : 1.0;"
           "\n{0}%s = o2n_k > 0.0 && (uint(%s) * 0x9E3779B1u >> 24) < %su ? ("
           % (*xyz, EYE, near, reach, least, int(m[4]) + 4, int(m[4]) + 4, m[3], m[2], m[3], m[4])).format(m[1])
    tail = new + tail[len(m[0]):]
    tail = re.sub(r"(\+ 44\) >> 2\)\] = )floatBitsToUint\(%s\);" % tall, r"\1floatBitsToUint(%s * o2n_grow);" % tall, tail)
    return text[:m.start()] + tail, 1


def lean(text):
    """(the shader, what changed in it) or (text, ()) for one that writes none of the lists."""
    done = []
    out = text
    for f in (leaves, stems, blades):
        out, n = f(out)
        if n:
            done.append((f.__name__, n))
    if not done:
        return text, ()
    out = _declare(out)
    out = re.sub(r"\nvoid main\(\)\s*\n", "\nfloat o2n_p = 1.0, o2n_k = 1.0, o2n_grow = 1.0;\n\nvoid main()\n", out, count=1)
    if "o2n_grow = 1.0;\n\nvoid main" not in out:
        raise ValueError("no main")
    return out, tuple(done)
