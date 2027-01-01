"""Mesh shaders that wait for memory less often (after o2n_mesh.py, o2n_hidden.py, o2n_batch.py; prueba111).

A thread of Ocarina of Time's plants spends most of its time waiting: each read whose address comes from an
earlier read is one more trip to memory, and the translated shaders made many trips that nothing needs. Each
pass here takes some away. None changes what a shader gives: the same vertices, the same indices.

payload()    A mesh workgroup fed by a task copied its task's whole payload (800 words) to shared memory, 25
             turns with a trip each, to read a handful of them. The body reads those from the buffer.
no_clears()  Every vertex position and index was set to 0 before the body wrote it. Only for shaders the caller
             has checked: what they draw, their body writes (prueba111/banco/borrado.py).
params()     The parameter words are read together at the start; those of the depth test (o2n_hidden.py) together
             before the first vertex, not again at each.
ranges()     The three places that remember a guest address range (one for each kind of raw read) become two that
             all share, the newest first: a range one read found is there for the next.
constants()  Words at fixed places of a storage buffer no one writes are read together where a function starts.
"""
import re


class Refused(ValueError):
    pass


_FILL = re.compile(
    r"        if \(lid < (\d+)u\)\n        \{\n            shared_memory\[lid < (\d+)u \? lid : (\d+)u\] = lid == 0u \? kk : 0u;\n        \}\n"
    r"        for \(uint w = lid; w < (\d+)u; w \+= 32u\)\n        \{\n.*?\n        \}\n", re.S)
_TPAY = re.compile(r"^layout \(binding = \d+, std430\) readonly buffer _o2n_tpay \{ uint o2n_tpay\[\]; \};\n", re.M)
_CLEAR_V = re.compile(
    r"        for \(uint v = lid; v < \d+u; v \+= 32u\)\n        \{\n            uint o = o2n_vertex\(v\);\n"
    r"(?:            o2n_mv\[o \+ \d+u\] = 0u;\n)+        \}\n")
_CLEAR_I = re.compile(
    r"        for \(uint n = lid; n < \d+u; n \+= 32u\)\n        \{\n            o2n_mi\[o2n_ib \+ n\] = o2n_vb;\n        \}\n")


def _close(s, i):
    """The place of the bracket that closes the one at s[i]."""
    a = s[i]
    b = {"(": ")", "[": "]", "{": "}"}[a]
    d = 0
    for j in range(i, len(s)):
        d += (s[j] == a) - (s[j] == b)
        if not d:
            return j
    raise Refused("an open bracket")


def payload(text):
    m = _FILL.search(text)
    if not m or not _TPAY.search(text):
        return text, 0
    head, low, pw = int(m[2]), int(m[3]), int(m[4])
    if int(m[1]) != head + 1 or low != head + pw:
        raise Refused("payload: another layout")
    line = re.search(r"            if \(w < min\((\d+)u, stride\)\)", m[0])
    if not line or "shared_memory[%du + w] = w == 0u ? kk : d;" % head not in m[0]:
        raise Refused("payload: another copy")
    fill = "        o2n_pf = from;\n        o2n_pl = min(%su, stride);\n        o2n_pk = kk;\n" % line[1]
    text = text[:m.start()] + fill + text[m.end():]
    decl = _TPAY.search(text)[0]
    text = text.replace(decl, "", 1)
    out, i, n = "", 0, 0
    d = re.search(r"^shared uint shared_memory\[(\d+)\];.*\n", text, re.M)
    if not d or int(d[1]) != low + 1:
        raise Refused("payload: other shared memory")
    helper = decl + """// Ounce2NX (o2n_wait.py): the words the stage's shared memory held: the workgroup's number, its task's payload.
uint o2n_pf = 0u, o2n_pl = 0u, o2n_pk = 0u;
uint o2n_pay(uint i)
{
    uint w = i - %du;
    bool k = w < o2n_pl;
    uint v = o2n_tpay[o2n_pf + (k ? w : 0u)];
    return w == 0u || i == 0u ? o2n_pk : k ? v : 0u;
}
""" % head
    text = text[:d.start()] + helper + text[d.end():]
    while True:
        j = text.find("shared_memory[", i)
        if j < 0:
            break
        e = _close(text, j + 13)
        if re.match(r"\s*(?:[-+*/|&^]|<<|>>)?=(?!=)", text[e + 1:]):
            raise Refused("payload: the body writes shared memory")
        arg = text[j + 14:e]
        n += 1
        # The argument may hold such a read itself: go on inside it.
        if re.fullmatch(r"\d+u?", arg):
            new = "o2n_pk" if int(arg.strip("u")) in (0, head) else "o2n_pay(%du)" % int(arg.strip("u"))
            text = text[:j] + new + text[e + 1:]
        else:
            text = text[:j] + "o2n_pay(uint(" + arg + "))" + text[e + 1:]
        i = j
    return text, n


def no_clears(text):
    text, a = _CLEAR_V.subn("", text)
    text, b = _CLEAR_I.subn("", text)
    return text, a + b


def params(text):
    mb = re.search(r"^void main\(\)\s*\{\n", text, re.M)
    dec = re.search(r"^layout \(binding = \d+, std430\) (?:readonly )?buffer _o2n_mp \{ uint o2n_mp\[\]; \};\n", text, re.M)
    if not mb or not dec:
        raise Refused("params: no wrapper")
    main = text[mb.end():]
    first = {int(x) for x in re.findall(r"o2n_mp\[(\d+)u?\]", main)} | {7}
    first -= {29, 30}  # those of the light's step: rarely run
    box = set()
    b = text.find("void o2n_box(")
    if b >= 0:
        box = {int(x) for x in re.findall(r"o2n_mp\[(\d+)u?\]", text[:mb.start()])} - first - {28, 29, 30}
    text = re.sub(r"o2n_mp\[(\d+)u?\]", lambda m: "o2n_m%s" % m[1] if int(m[1]) in first | box else m[0], text)
    names = sorted(first | box)
    text = text.replace(dec[0], dec[0] + "// Ounce2NX (o2n_wait.py): parameter words, read together.\nuint " +
                        ", ".join("o2n_m%d = 0u" % k for k in names) + ";\n", 1)
    text = re.sub(r"^void main\(\)\s*\{\n", lambda m: m[0] + "".join("    o2n_m%d = o2n_mp[%d];\n" % (k, k) for k in sorted(first)), text, count=1, flags=re.M)
    if box:
        body = text.index("void o2n_mesh_body()\n{\n", )
        at = re.search(r"^    if \(o2n_w0\)\n    \{\n        o2n_box\(|^    bool o2n_on = ", text[body:], re.M)
        if not at:
            raise Refused("params: no first box")
        at = body + at.start()
        pre = "".join("    o2n_m%d = o2n_mp[%d];\n" % (k, k) for k in sorted(box))
        text = text[:at] + pre + text[at:]
        if re.search(r"o2n_m(?:%s)\b" % "|".join(map(str, sorted(box))), text[body:at]):  # its own words start here
            raise Refused("params: a depth test word before the first box")
    return text, len(names)


def const_params(text):
    """The draw's parameter words from uniform buffer 0, where the engine binds them since prueba111
    (nvn_dk.c mesh_bind_params): a constant is an operand, not a trip to memory. Instead of params."""
    dec = re.search(r"^layout \(binding = 13, std430\) (?:readonly )?buffer _o2n_mp \{ uint o2n_mp\[\]; \};\n", text, re.M)
    sup = re.search(r"^layout \(binding = 0, std140\) uniform _support_buffer\n\{.*?^\} support_buffer;\n", text, re.M | re.S)
    if not dec or not sup or "support_buffer." in text or "o2n_m0 = o2n_mp" in text:
        raise Refused("const_params: no wrapper, or one that reads the support buffer")
    text = text.replace(sup[0], "", 1).replace(dec[0], "// Ounce2NX (o2n_wait.py): the parameter words as constants.\n"
                                               "layout (binding = 0, std140) uniform _o2n_mpu\n{\n    uvec4 data[16];\n} o2n_mpu;\n", 1)
    text, n = re.subn(r"\bo2n_mp\[(\d+)u?\]", lambda m: "o2n_mpu.data[%d].%s" % (int(m[1]) >> 2, "xyzw"[int(m[1]) & 3]), text)
    if re.search(r"\bo2n_mp\b", text) or not n:
        raise Refused("const_params: a word whose place is not fixed")
    return text, n


_RAW = r"^int %s\(int a0, int a1\)\n\{\n.*?^\}\n"


def ranges(text):
    if "void o2n_rb_find(" not in text:
        return text, 0
    tab = re.search(r"uint h = (cp_s\d+)\.data\[\(c & 0x1FFFu\)", text)
    if not tab:
        raise Refused("ranges: no table")
    tab = tab[1]
    f0 = text.index("// Ounce2NX (o2n_batch.py): the range of the last batch")
    f1 = re.compile(r"^uvec2 o2n_rb_at\(.*?^\}\n", re.M | re.S).search(text, f0).end()
    find = text[f0:f1]
    text = text[:f0] + text[f1:]
    find = find.replace("uint o2n_rb_s0 = 0u, o2n_rb_s1 = 0u, o2n_rb_z = 0u, o2n_rb_d0 = 0u, o2n_rb_d1 = 0u;",
                        "uint o2n_rb_s0 = 0u, o2n_rb_s1 = 0u, o2n_rb_z = 0u, o2n_rb_d0 = 0u, o2n_rb_d1 = 0u;\n"
                        "uint o2n_rc_s0 = 0u, o2n_rc_s1 = 0u, o2n_rc_z = 0u, o2n_rc_d0 = 0u, o2n_rc_d1 = 0u;", 1)
    if "o2n_rc_z" not in find:
        raise Refused("ranges: another memory of the last range")
    find += """// Ounce2NX (o2n_wait.py): brings the range of an address to the front: the one before it, or a new one.
void o2n_rb_get(uint a0, uint a1)
{
    if (!o2n_rb_in(a0, a1))
    {
        uint s0 = o2n_rb_s0, s1 = o2n_rb_s1, z = o2n_rb_z, d0 = o2n_rb_d0, d1 = o2n_rb_d1;
        o2n_rb_s0 = o2n_rc_s0;
        o2n_rb_s1 = o2n_rc_s1;
        o2n_rb_z = o2n_rc_z;
        o2n_rb_d0 = o2n_rc_d0;
        o2n_rb_d1 = o2n_rc_d1;
        o2n_rc_s0 = s0;
        o2n_rc_s1 = s1;
        o2n_rc_z = z;
        o2n_rc_d0 = d0;
        o2n_rc_d1 = d1;
        if (!o2n_rb_in(a0, a1))
        {
            o2n_rb_find(a0, a1);
        }
    }
}
uvec2 o2n_rb_ad(uint a0, uint a1)
{
    bool k = o2n_rb_in(a0, a1);
    if (!k)
    {
        o2n_rb_get(a0, a1);
        if (!o2n_rb_in(a0, a1))
        {
            // In no range: zeros, as before.
            return uvec2(TAB.data[4], TAB.data[5]);
        }
    }
    return o2n_rb_at(a0, a1);
}
""".replace("TAB", tab)
    n = 0
    for name in ("LoadMultiRaw", "LoadMultiRawV4"):
        m = re.search(_RAW % name, text, re.M | re.S)
        if not m:
            continue
        tail = re.search(r"uint o2n_l = o2n_a0 \+ o2n_rl\d_d0;\n\s*uvec2 o2n_p = [^\n]*\n(\s*return int\([^\n]*\n\}\n)$", m[0])
        if not tail:
            raise Refused("ranges: another raw load")
        text = text[:m.start()] + "int %s(int a0, int a1)\n{\n    uvec2 o2n_p = o2n_rb_ad(uint(a0), uint(a1));\n%s" % (name, tail[1]) + text[m.end():]
        n += 1
    text = re.sub(r"^uint o2n_rl\d_s0 = 0u.*\n", "", text, flags=re.M)
    if "o2n_rl" in text:
        raise Refused("ranges: another use of a range")
    text, k = re.subn(r"        o2n_rb_find\((uint\(a0\), uint\(b0\))\);", r"        o2n_rb_get(\1);", text)
    first = re.search(_RAW % "LoadMultiRaw(?:V4)?", text, re.M | re.S)
    at = first.start() if first else f0
    text = text[:at] + find + "\n" + text[at:]
    return text, n + k


def constants(text, func, bufs, least=2):
    """The words at fixed places of bufs (names such as cp_s1) that func reads, read together at its start."""
    m = re.search(r"^void %s\(\)\s*\{\n" % func, text, re.M)
    if not m:
        return text, 0
    end = text.index("\n}\n", m.end())
    body = text[m.end():end]
    n = 0
    pre = ""
    for b in bufs:
        if re.search(r"\b%s\.data\[[^;]*\] *(?:[-+|&^]?=)(?!=)|atomic\w*\(%s\." % (b, b), text):
            raise Refused("constants: %s is written" % b)
        ks = sorted({int(x, 0) for x in re.findall(r"\b%s\.data\[(0x[0-9A-Fa-f]+|\d+)\]" % b, body)})
        if len(ks) < least:
            continue
        for k in ks:
            pre += "    uint o2n_k%s_%d = %s.data[%d];\n" % (b[4:], k, b, k)
        body = re.sub(r"\b%s\.data\[(0x[0-9A-Fa-f]+|\d+)\]" % b, lambda q: "o2n_k%s_%d" % (b[4:], int(q[1], 0)), body)
        n += len(ks)
    return text[:m.end()] + pre + body + text[end:], n


_ALONE = """        if (o2n_rb_quick(o2n_a0, o2n_a1))
        {
            RL_s0 = o2n_rb_s0;
            RL_s1 = o2n_rb_s1;
            RL_e0 = o2n_rb_s0 + o2n_rb_z;
            RL_e1 = o2n_rb_s1 + (RL_e0 < o2n_rb_s0 ? 1u : 0u);
            RL_d0 = o2n_rb_d0;
            RL_d1 = o2n_rb_d1;
        }
        else
        {
"""


def quick(text):
    """The search of an address's range in one trip to memory (include/o2n/gmem.h, o2n_gmem_quick): the table bound
    must hold the words behind its rows, as the engine from prueba111 on makes it. What is not there is searched as before."""
    if "o2n_tq" in text:
        raise Refused("quick: there already")
    m = re.search(r"^void o2n_rb_find\(uint a0, uint a1\)\n\{\n    uint c = a1 << 11 \| a0 >> 21;\n    uint h = (cp_s\d+)\.data", text, re.M)
    alone = not m
    if alone:  # flat_raw's own search, in each kind of load
        m = re.search(r"^        uint o2n_h = ([cvf]p_s\d+)\.data\[\(o2n_c & 0x1FFFu\) \* 8u \+ 7u\];", text, re.M)
        if not m:
            return text, 0
    d = re.search(r"^layout \(binding = (\d+), std430\) (?:\w+ )*buffer _%s\b" % m[1], text, re.M)
    if not d or not alone and "bool o2n_rb_in(uint a0, uint a1)\n" not in text:
        raise Refused("quick: another table")
    new = """layout (binding = %s, std430) readonly buffer _o2n_tq { uvec4 o2n_tq[]; };
// Ounce2NX (o2n_wait.py): the range of an address, by its 64 KiB page or its 2 MiB chunk, in one read.
bool o2n_rb_quick(uint a0, uint a1)
{
    uint n = a1 << 16 | a0 >> 16, t = n >> 14;
    uint c = n >> 5, u = c >> 11;
    uvec4 p = o2n_tq[16384u + ((n ^ t * 0x9E5u) & 0x3FFFu)];
    uvec4 q = o2n_tq[32768u + ((c ^ u * 0x9E5u) & 0x7FFu)];
    t |= 0x400u;
    u |= 0x400u;
    bool k0 = p.y >> 18 == t, k1 = p.w >> 18 == t, k2 = q.y >> 18 == u, k3 = q.w >> 18 == u;
    uint d = k0 ? p.x : k1 ? p.z : k2 ? q.x : q.z;
    uint w = k0 ? p.y : k1 ? p.w : k2 ? q.y : q.w;
    uint f = w & 511u, g = w >> 9 & 511u, b = a0 & 0xFFE00000u;
    bool e = (d & 0x10000000u) != 0u; // the range covers the chunk: f chunks before it, g after it
    o2n_rb_s0 = e ? b - (f << 21) : b + (f << 12);
    o2n_rb_s1 = a1 - (e && f << 21 > b ? 1u : 0u);
    o2n_rb_d0 = d << 12;
    uint l = a0 + o2n_rb_d0, x = a1 + (l < a0 ? 1u : 0u);
    o2n_rb_d1 = ((x + (d >> 20)) & 0xFFu) - x;
    bool k = (k0 || k1 || k2 || k3) && a1 < 0x100u;
    o2n_rb_z = !k ? 0u : e ? (g + f + 1u) << 21 : (g - f + 1u) << 12;
    return a0 - o2n_rb_s0 < o2n_rb_z;
}
""" % d[1]
    if alone:
        if "o2n_rb_" in text:
            raise Refused("quick: another range")
        new = new.replace("// Ounce2NX", "uint o2n_rb_s0, o2n_rb_s1, o2n_rb_z, o2n_rb_d0, o2n_rb_d1;\n// Ounce2NX", 1)
        n = 0
        for name in ("LoadMultiRaw", "LoadMultiRawV2", "LoadMultiRawV4"):
            f = re.search(_RAW % name, text, re.M | re.S)
            if not f:
                continue
            g = re.sub(r"^        // Ounce2NX \(o2n_mesh\.py flat_raw\)\n(.*?)^    \}\n(?=    uint o2n_l = )", lambda b: _ALONE.replace("RL", re.search(r"o2n_rl\d", b[1])[0]) + b[1] + "        }\n    }\n", f[0], count=1, flags=re.M | re.S)
            if g == f[0]:
                raise Refused("quick: another raw load")
            if not n:
                g = new + g
            text = text[:f.start()] + g + text[f.end():]
            n += 1
        return text, n
    text = text[:m.start()] + new + text[m.start():]
    return text.replace("void o2n_rb_find(uint a0, uint a1)\n{\n", "void o2n_rb_find(uint a0, uint a1)\n{\n"
                        "    if (o2n_rb_quick(a0, a1))\n    {\n        return;\n    }\n", 1), 1


def _top(text, name, seen=()):
    """The greatest value of an int that is only ever small constants, None when it is anything else."""
    if name in seen:
        return None
    best = None
    for r in re.findall(r"^\s*%s = ([^;]*);" % name, text, re.M):
        m = re.fullmatch(r"(?:.*[^ ] \? )?(\d+)(?: : (\d+))?", r)
        if m and ("?" in r) == (m[2] is not None):
            v = max(int(m[1]), int(m[2] or 0))
        elif re.fullmatch(r"temp_\d+", r):
            v = _top(text, r, seen + (name,))
        else:
            v = None
        if v is None:
            return None
        best = v if best is None else max(best, v)
    return best


def sums(text):
    """The sum of a small number over the workgroup's running threads, which the translation takes one thread after
    the other (32 reads of another thread, 32 choices, 32 sums): the count of the threads with each of its bits."""
    n = 0
    for m in reversed(list(re.finditer(r"^( *)(temp_\d+) = readInvocationARB\(intBitsToFloat\((temp_\d+)\), 0u\);\n", text, re.M))):
        lines = text[m.start():].split("\n", 65)[:64]
        val, mask, last, late = m[3], None, None, None
        ok = len(lines) == 64
        for i in range(32):
            if not ok:
                break
            r = re.fullmatch(r" *(temp_\d+) = readInvocationARB\(intBitsToFloat\(%s\), %du\);" % (val, i), lines[2 * i])
            a = re.fullmatch(r" *(temp_\d+) = \(int\((temp_\d+)%s\) & 1\) != 0 \? (.*);" % (" >> %d" % i if i else ""), lines[2 * i + 1])
            if r and not a and i == 31:  # the last of the sums where it is used
                late = "(int(%s >> 31) & 1) != 0 ? %s + floatBitsToInt(%s) : %s" % (mask, last, r[1], last)
                ok = text.count(late) == 1 and len(re.findall(r"\b%s\b" % last, text)) == 4 \
                    and len(re.findall(r"\b%s\b" % r[1], text)) == 3
                lines = lines[:63]
                break
            if not r or not a or mask not in (None, a[2]):
                ok = False
                break
            mask = a[2]
            want = "%s + floatBitsToInt(%s) : %s" % (last, r[1], last) if i else "floatBitsToInt(%s) : 0" % r[1]
            ok = a[3] == want and (not i or len(re.findall(r"\b%s\b" % last, text)) == 4) \
                and len(re.findall(r"\b%s\b" % r[1], text)) == 3
            last = a[1]
        before = text[:m.start()].rstrip().rsplit("\n", 1)[-1].strip()
        top = _top(text, val) if ok else None
        if top is None or top > 15 or before != "%s = unpackUint2x32(ballotARB(true)).x;" % mask:
            continue
        s = " + ".join("(int(bitCount(unpackUint2x32(ballotARB((%s & %d) != 0)).x)) << %d)" % (val, 1 << b, b)
                       for b in range(max(1, top.bit_length())))
        rest = text[m.start() + sum(len(l) + 1 for l in lines):]
        text = text[:m.start()] + "%s%s = %s; // Ounce2NX (o2n_wait.py): the sum over the threads\n" % (m[1], last, s) \
            + (rest.replace(late, last) if late else rest)
        n += 1
    return text, n


_TWIN = re.compile(r"\b(cp_s\d+)\.data\[int\(uint\((temp_\d+(?: \* \d+)?) \+ (0x[0-9A-Fa-f]+|\d+)\) >> 2\)\]")


def _blocks(lines):
    """Each line's enclosing blocks, as a tuple of the lines that opened them."""
    out, now = [], []
    for i, l in enumerate(lines):
        s = l.strip()
        if s.startswith("}") and now:
            now.pop()
        out.append(tuple(now))
        if s.endswith("{") or s == "{":
            now.append(i)
    return out


def _body(text, name):
    m = re.search(r"^void %s\([^)]*\)\s*\{\n" % name, text, re.M)
    if not m:
        return None
    return m.end(), text.index("\n}\n", m.end()) + 1


def twins(text, names=("o2n_mesh_body", "o2n_light"), near=256):
    """The fields of a record read when the first of them is: the translation reads each where it is used, and every
    one of those then waits for memory by itself. A thread that reads one field of a record has the record's place in
    range, so its other fields within near bytes are there to read as well."""
    n = 0
    for name in names:
        at = _body(text, name)
        if not at:
            continue
        lines = text[at[0]:at[1]].split("\n")
        blocks = _blocks(lines)
        seen = {}
        for i, l in enumerate(lines):
            for m in _TWIN.finditer(l):
                seen.setdefault((m[1], m[2]), []).append((i, int(m[3], 0), m[0]))
        add = {}
        for (buf, base), uses in seen.items():
            if re.search(r"\b%s\.data\[[^;=]*\] *(?:[-+|&^]?=)(?!=)|atomic\w*\(%s\." % (buf, buf), text):
                continue
            if len(re.findall(r"^\s*%s = " % base.split()[0], "\n".join(lines), re.M)) != 1:
                continue
            left = sorted(uses)
            while left:
                i, c, _ = left[0]
                l = lines[i]
                clean = re.match(r"\s*(?:temp_\d+|if) ", l) and not re.search(r"&&|\|\||\?|for \(|while", l)
                mine = [u for u in left if abs(u[1] - c) <= near and blocks[u[0]][:len(blocks[i])] == blocks[i]] if clean else []
                if len({u[0] for u in mine}) > 1 and len({u[1] for u in mine}) > 1:
                    for k in sorted({(u[1], u[2]) for u in mine}):
                        v = "o2n_tw%d" % (n + sum(len(q) for q in add.values()))
                        add.setdefault(i, []).append("uint %s = %s;" % (v, k[1]))
                        for u in mine:
                            if u[2] == k[1]:
                                lines[u[0]] = lines[u[0]].replace(k[1], v)
                    left = [u for u in left if u not in mine]
                else:
                    left = left[1:]
        for i in sorted(add, reverse=True):
            pad = re.match(r" *", lines[i])[0]
            lines[i:i] = [pad + "// Ounce2NX (o2n_wait.py): a record's fields, read together."] + [pad + a for a in add[i]]
        n += sum(len(q) for q in add.values())
        text = text[:at[0]] + "\n".join(lines) + text[at[1]:]
    return text, n


def pays(text, name="o2n_mesh_body"):
    """The task's words whose place in the payload no read decides, all at the start of the body: o2n_pay answers any
    index (0 past the payload)."""
    at = _body(text, name)
    if not at or """    bool k = w < o2n_pl;
    uint v = o2n_tpay[o2n_pf + (k ? w : 0u)];
    return w == 0u || i == 0u ? o2n_pk : k ? v : 0u;
""" not in text:
        return text, 0
    lines = text[at[0]:at[1]].split("\n")
    blocks = _blocks(lines)
    defs = {}
    for i, l in enumerate(lines):
        m = re.match(r"\s*(temp_\d+) = (.*);$", l)
        if m:
            defs.setdefault(m[1], []).append((i, m[2]))
    known = {}

    def pure(v, deep=0):
        """v's value from the thread's number, the task's and constants, None when it hangs on anything else."""
        if v in known:
            return known[v]
        known[v] = None
        d = defs.get(v, [])
        if len(d) == 1 and not blocks[d[0][0]] and deep < 9:
            known[v] = expr(d[0][1], deep + 1)
        return known[v]

    def expr(e, deep=0):
        bare = re.sub(r"\b(?:temp_\d+|0x[0-9A-Fa-f]+u?|\d+u?|int|uint|min|max|floatBitsToU?[Ii]nt|u?intBitsToFloat|"
                      r"gl_SubGroupInvocationARB|gl_LocalInvocationID\.x|o2n_pk)\b|[-+*&|<>(), ]", "", e)
        if bare or len(e) > 400:
            return None
        out, last = "", 0
        for m in re.finditer(r"\btemp_\d+\b", e):
            p = pure(m[0], deep)
            if p is None:
                return None
            out += e[last:m.start()] + "(" + p + ")"
            last = m.end()
        out += e[last:]
        return out if len(out) < 400 else None

    got = {}
    for i, l in enumerate(lines):
        at_ = 0
        while True:
            j = l.find("o2n_pay(", at_)
            if j < 0:
                break
            k, deep = j + 8, 1
            while deep:
                deep += {"(": 1, ")": -1}.get(l[k], 0)
                k += 1
            p = expr(l[j + 8:k - 1])
            if p is None:
                at_ = k
                continue
            v = got.setdefault(p, "o2n_pw%d" % len(got))
            l = l[:j] + v + l[k:]
            at_ = j + len(v)
        lines[i] = l
    if len(got) < 2 or len(got) > 12:
        return text, 0
    pre = "    // Ounce2NX (o2n_wait.py): the task's words, read together.\n" + \
        "".join("    uint {0}i = {1}, {0}w = {0}i - 4u;\n    bool {0}k = {0}w < o2n_pl;\n".format(v, p) for p, v in got.items()) + \
        "".join("    uint {0}v = o2n_tpay[o2n_pf + ({0}k ? {0}w : 0u)];\n".format(v) for v in got.values()) + \
        "".join("    uint {0} = {0}w == 0u || {0}i == 0u ? o2n_pk : {0}k ? {0}v : 0u;\n".format(v) for v in got.values())
    # behind the declarations
    return text[:at[0]] + pre + "\n".join(lines) + text[at[1]:], len(got)


def probes(text):
    """The light grid's five pointers (words 0 to 9 of one buffer: its sizes, its box, cells, bricks, light) are each
    looked up in the address table when the chain of reads comes to them: a trip each, between the chain's own. All
    five looked up at once, before the first. Behind quick, and ranges where there are batches of reads. (At the
    start of the function, over the reads there, it was slower: the words have to be there first.)"""
    if "bool o2n_rb_quick(uint a0, uint a1)" not in text or "o2n_pick(" in text:
        return text, 0
    batches = "void o2n_rb_find(" in text
    if batches and "void o2n_rb_get(" not in text:
        return text, 0  # ranges first: LoadMultiRaw has a range of its own otherwise
    word = r"(?:(cp_s\d+)\.data\[(\d+)\]|o2n_k(\d+)_(\d+))"
    total = 0
    for fn in ("o2n_mesh_body", "o2n_light"):
        at = _body(text, fn)
        if not at:
            continue
        lines = text[at[0]:at[1]].split("\n")
        blocks = _blocks(lines)
        defs = {}
        for i, l in enumerate(lines):
            m = re.match(r"\s*(temp_\d+) = (.*);$", l)
            if m:
                defs.setdefault(m[1], []).append((i, m[2]))

        def name(m):
            return ("cp_s" + m[3], int(m[4])) if m[3] else (m[1], int(m[2]))

        def base(e, deep=0):
            """The pointer an address was made from: the last thing added that leads to one."""
            for v in reversed(list(re.finditer(r"\btemp_\d+\b|\b" + word, e))):
                if not v[0].startswith("temp_"):
                    return name(v), None
                for i, x in defs.get(v[0], []):
                    m = re.fullmatch(r"(?:uintBitsToFloat|int)?\(?" + word + r"\)?", x)
                    if m:
                        return name(m), i
                    if deep < 8:
                        r = base(x, deep + 1)
                        if r:
                            return r
            return None
        uses = []
        for i, l in enumerate(lines):
            m = re.match(r"\s*(?:temp_\d+ = )?(?:u?intBitsToFloat\()?(o2n_rb[14]_\d+|LoadMultiRaw(?:V4)?)\(", l)
            b = m and base(l[m.end():].split(", ")[0])
            if b:
                uses.append((i, m[1], b[0], b[1]))
        # each chain begins at the box's pointer, words 2 and 3
        groups = []
        for u in uses:
            if u[2][1] == 2 and (not groups or any(v[2][1] != 2 for v in groups[-1]) and
                                 (groups[-1][-1][2][1] in (6, 7, 8, 9) or groups[-1][-1][2][0] != u[2][0])):
                groups.append([])
            if groups and u[2][0] == (groups[-1][0][2][0] if groups[-1] else u[2][0]) and u[2][1] < 10:
                groups[-1].append(u)
        put = {}
        for g in groups:
            at_ = g[0][3]
            if at_ is None or {u[2][1] // 2 for u in g} != {0, 1, 2, 3, 4} \
                    or any(blocks[u[0]][:len(blocks[at_])] != blocks[at_] for u in g):
                continue
            buf = g[0][2][0]
            if re.search(r"\b%s\.data\[[^;=]*\] *(?:[-+|&^]?=)(?!=)|atomic\w*\(%s\." % (buf, buf), text):
                continue
            t = "o2n_p%d" % total
            have = lambda k: ("o2n_k%s_%d" if re.search(r"^\s*uint o2n_k%s_%d = " % (buf[4:], k), "\n".join(lines[:at_]), re.M)
                              else "cp_s%s.data[%d]") % (buf[4:], k)
            code = ["// Ounce2NX (o2n_wait.py): the light grid's five pointers, looked up at once."]
            code += ["uint %sw%d = %s;" % (t, k, have(k)) for k in range(10)]
            for j in range(5):
                a0, a1 = "%sw%d" % (t, 2 * j), "%sw%d" % (t, 2 * j + 1)
                code += ["uvec4 %sp%d = o2n_tq[o2n_tpage(%s, %s)], %sq%d = o2n_tq[o2n_tchunk(%s, %s)];" %
                         (t, j, a0, a1, t, j, a0, a1)]
            for j in range(5):
                a0, a1 = "%sw%d" % (t, 2 * j), "%sw%d" % (t, 2 * j + 1)
                code += ["uint %sz%d, %sa%d, %sb%d;" % (t, j, t, j, t, j),
                         "o2n_pick(%sp%d, %sq%d, %s, %s, %sz%d, %sa%d, %sb%d);" % (t, j, t, j, a0, a1, t, j, t, j, t, j)]
            put.setdefault(at_, []).extend(code)
            last = None
            for u in g:
                j = u[2][1] // 2
                own = "" if batches else ("1" if u[1].endswith("V4") else "0")
                if last == (j, own, blocks[u[0]]):
                    continue
                last = (j, own, blocks[u[0]])
                v = (t, 2 * j, t, 2 * j + 1, t, j, t, j, t, j)
                put.setdefault(u[0], []).append(
                    "o2n_rb_s0 = %sw%d; o2n_rb_s1 = %sw%d; o2n_rb_z = %sz%d; o2n_rb_d0 = %sa%d; o2n_rb_d1 = %sb%d;" % v if batches else
                    "o2n_rl{0}_s0 = {1}w{2}; o2n_rl{0}_s1 = {1}w{3}; o2n_rl{0}_e0 = {1}w{2} + {1}z{4}; "
                    "o2n_rl{0}_e1 = {1}w{3} + ({1}w{2} + {1}z{4} < {1}w{2} ? 1u : 0u); o2n_rl{0}_d0 = {1}a{4}; o2n_rl{0}_d1 = {1}b{4};"
                    .format(re.search(r"^int LoadMultiRaw%s\(int a0, int a1\)\n\{.*?o2n_rl(\d)_" % ("V4" if own == "1" else ""),
                                      text, re.M | re.S)[1], t, 2 * j, 2 * j + 1, j))
            total += 1
        for i in sorted(put, reverse=True):
            pad = re.match(r" *", lines[i])[0]
            lines[i:i] = [pad + c for c in put[i]]
        text = text[:at[0]] + "\n".join(lines) + text[at[1]:]
    if not total:
        return text, 0
    a = "bool o2n_rb_quick(uint a0, uint a1)\n"
    return text.replace(a, """uint o2n_tpage(uint a0, uint a1)
{
    uint n = a1 << 16 | a0 >> 16;
    return 16384u + ((n ^ (n >> 14) * 0x9E5u) & 0x3FFFu);
}
uint o2n_tchunk(uint a0, uint a1)
{
    uint c = a1 << 11 | a0 >> 21;
    return 32768u + ((c ^ (c >> 11) * 0x9E5u) & 0x7FFu);
}
// From an address on: how many bytes its range has left (0: not found), and what to add.
void o2n_pick(uvec4 p, uvec4 q, uint a0, uint a1, out uint z, out uint d0, out uint d1)
{
    uint t = a1 << 2 | a0 >> 30 | 0x400u, u = a1 | 0x400u;
    bool k0 = p.y >> 18 == t, k1 = p.w >> 18 == t, k2 = q.y >> 18 == u, k3 = q.w >> 18 == u;
    uint d = k0 ? p.x : k1 ? p.z : k2 ? q.x : q.z;
    uint w = k0 ? p.y : k1 ? p.w : k2 ? q.y : q.w;
    uint f = w & 511u, g = w >> 9 & 511u, b = a0 & 0x1FFFFFu;
    bool e = (d & 0x10000000u) != 0u;
    uint n = e ? (g + 1u) << 21 : (g + 1u) << 12;
    bool k = (k0 || k1 || k2 || k3) && a1 < 0x100u && b < n && (e || b >= f << 12);
    z = k ? n - b : 0u;
    d0 = d << 12;
    uint l = a0 + d0, x = a1 + (l < a0 ? 1u : 0u);
    d1 = ((x + (d >> 20)) & 0xFFu) - x;
}
""" + a, 1), total
