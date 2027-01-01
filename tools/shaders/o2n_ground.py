"""The ground's pixel shaders without the materials that do not show (Ocarina of Time).

A pixel of the ground reads two or three materials (colour and normal, by textureGrad) and lets the higher one
through: the height h = weight + (weight < 0.065 ? 0 : 1.8 * texture alpha), and between a and b the share of b is
0.5 + (min(ha + 0.3, max(ha, hb)) - ha) / 0.6 - (min(hb + 0.3, max(ha, hb)) - hb) / 0.6, clamped by its min's. So
where b's weight is under 0.065 and a's is at least 0.3 over it, b's share is 0 whatever the textures say (an alpha
is never negative), and the other way round it is 1. Most of the ground is one material there: those reads are left
out, two of four or up to four of six. The third material's share looks at a's height alone in one of its terms,
so it is left out only where that is at least 0.3 over its own too.

The result is the same but for the rounding of a share of 1 or 0 (some 1e-7)."""
import re

_TEX = r"^( *)(%s) = (textureGrad\(\w+, (.+))\.(xyzw|xyz);\n"
_HIGH = re.compile(r"^ *(temp_\d+) = fma\((temp_\d+)\.w \* 1\.79999995, (?:!\((temp_\d+) < 0\.0649999976\) \? 1\.0 : 0\.0|(temp_\d+)), (temp_\d+)\);$", re.M)
_SHARE = re.compile(r"^ *temp_\d+ = fma\(\(-\((temp_\d+)\)\) \+ min\(\1 \+ 0\.300000012, (?:temp_\d+|max\(.+?\))\), 1\.66666663, .+, -1\.66666663, 0\.5\)\);$", re.M)


class Refused(ValueError):
    pass


def skip_unseen(text):
    """text with those reads behind a test; how many materials it has."""
    high = _HIGH.findall(text)
    if len(high) not in (2, 3) or len(_SHARE.findall(text)) != len(high) - 1:
        raise Refused("not the ground's blend: %d heights, %d shares" % (len(high), len(_SHARE.findall(text))))
    tex, w = [h[1] for h in high], [h[4] for h in high]
    for h in high:
        if h[2] and h[2] != h[4]:
            raise Refused("a height of two weights")
    a, b = w[0], w[1]
    no_a = "%s < 0.0649999976 && %s >= %s + 0.300000012" % (a, b, a)
    no_b = "%s < 0.0649999976 && %s >= %s + 0.300000012" % (b, a, b)
    cond = [no_a, no_b]
    if len(w) == 3:
        c = w[2]
        cond.append("%s < 0.0649999976 && %s >= %s + 0.300000012 && (%s >= %s + 0.300000012 || %s)" % (c, a, c, b, c, no_b))
    for t, skip in zip(tex, cond):
        m = re.search(_TEX % t, text, re.M)
        if not m or m[5] != "xyzw":
            raise Refused("no colour read of " + t)
        o = [x for x in re.finditer(_TEX % r"temp_\d+", text, re.M) if x[4] == m[4] and x[2] != t]
        if len(o) != 1 or o[0][5] != "xyz" or o[0].start() < m.end():
            raise Refused("no normal read beside " + t)
        o, p = o[0], m[1]
        text = text[:o.start()] + text[o.end():]
        text = (text[:m.start()] + "%s%s = vec4(0.0);\n%s%s = vec3(0.0);\n%sif (!(%s))\n%s{\n%s    %s = %s.xyzw;\n%s    %s = %s.xyz;\n%s}\n"
                % (p, t, p, o[2], p, skip, p, p, t, m[3], p, o[2], o[3], p) + text[m.end():])
    return text, len(w)


def hole_texel(text):
    """The terrain's depth pass drops the pixels of its holes by the nearest texel of a mask, which it takes from two
    gathers (one a channel) and a choice of one of their four values: that texel read once. Its fraction has the
    1/512 of the hardware's gather, kept here."""
    m = re.search(r"^    temp_2 = textureGather\((\w+), vec3\(temp_0, temp_1, float\(0\)\), 0\)\.xyzw;\n"
                  r"    temp_3 = textureGather\(\1, vec3\(temp_0, temp_1, float\(0\)\), 1\)\.xyzw;\n"
                  r"    temp_4 = fma\(temp_0, (\w+\.data\[\d+\]\.\w), -0\.498046875\);\n"
                  r"    temp_5 = fma\(temp_1, \2, -0\.498046875\);\n", text, re.M)
    end = text.rfind("}")
    if not m or "max(temp_17, temp_22) > 0.501860797" not in text or text.count("discard;") != 1 \
            or text.count("out_attr0.x = ") != 2 or "    out_attr0.w = 1.0;\n    return;\n}" not in text:
        return text, 0
    return text[:m.start()] + """    // Ounce2NX (o2n_ground.py): the nearest texel of the holes' mask, read once.
    vec2 o2n_c = floor(vec2(temp_0, temp_1) * %s + 0.001953125) + 0.5;
    vec2 o2n_t = textureLod(%s, vec3(o2n_c * (1.0 / %s), 0.0), 0.0).xy;
    if (max(o2n_t.x, o2n_t.y) > 0.501860797)
    {
        discard;
    }
    out_attr0 = vec4(1.0);
""" % (m[2], m[1], m[2]) + text[end:], 1
