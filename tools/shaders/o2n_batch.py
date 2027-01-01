"""Raw loads of translated task and mesh shaders taken together (used by prueba108/banco/lote.py; not in o2n_meshbuild.py yet).

Every read through a guest address (LoadMultiRaw, LoadMultiRawV4: o2n_mesh.py flat_raw) first looks whether the
address is in the range found last, with a copy of the search behind a branch. Ocarina of Time's ground grass
(3fa631a86435d3e8) makes 72 of them, nearly all into one buffer: 100 KiB of code of which a thread runs a
third, and a branch between each read and the next.

In each straight run of code this pass puts reads whose addresses do not depend on one another in one call,
which tests all their addresses, searches once when one is out of the range, and then makes the reads with no
branch between them, so that they are on their way at once. When they are not all in one range the call makes
them one by one with the old helpers.

The results are the same: a read moves past no write (nor past a line this pass does not know), a statement
moves only past those it does not depend on, and verify() works out both forms symbolically: the same lines
with effects in the same order with the same values, and every temporary with the same value at the end of each
run. A function that fails it is left as it was.
"""
import re

import o2n_hoist as oh

LOADS = ("LoadMultiRaw", "LoadMultiRawV4")
_LOAD = re.compile(r"^(\s*)(\w+) = (LoadMultiRaw(?:V4)?)\((.*)\);$")
_VEC = re.compile(r"^\s*(\w+) = uintBitsToFloat\(gmem_vec\[([012])\]\);$")
_CALL = re.compile(r"^\s*o2n_rb(1|4)_(\d+)\((.*)\);$")
_DECL = re.compile(r"^\s*(precise \w+|\w+) ((?!return\b)\w+);$")  # any type: what is not known here must not move
_DECL_SET = re.compile(r"^\s*(?:const |shared )?(precise \w+|\w+) ((?!return\b)\w+)(?:\[\w*\])?(?: = .*)?;$")
_CONST = re.compile(r"undef|gl_\w+")
_PURE_OWN = {"Helper_MultiplyHighU32"}
# Writes that no read through a guest address can see: the wrapper's own output buffers and shared memory.
_OWN_WRITE = re.compile(r"^\s*(?:o2n_mv|o2n_mi|shared_memory)\[.*\] = .*;$|^\s*o2n_(?:vertex|index)\(.*\);$")


class Refused(ValueError):
    pass


def split_args(s):
    out, depth, cur = [], 0, ""
    for c in s:
        if c == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
            continue
        depth += c in "(["
        depth -= c in ")]"
        cur += c
    return out + [cur.strip()]


def _calls(n, out):
    if n.kind == "call":
        out.add(n.val)
    for k in n.kids:
        _calls(k, out)
    return out


def _memory(n):
    """Whether the expression reads anything but temporaries, literals, constant buffers and built-ins."""
    if n.kind == "." and oh._uniform(n):
        return False
    if n.kind == "[]":
        return True
    if n.kind == "id" and not re.fullmatch(r"temp_\d+|undef|gl_\w+|o2n_hs\d+|o2n_bv\d+", n.val):
        return True
    return any(_memory(k) for k in n.kids)


def _names(lines):
    """{name: type} of every variable of the file, so that no line's use of one goes unseen: temporaries at file
    scope (the light step's), and those declared with a value or as an array."""
    res = {}
    for l in lines:
        m = _DECL.match(l) or _DECL_SET.match(l)
        if m:
            res[m[2]] = m[1].split()[-1]
    return res


def _loose(lines, new):
    """The run with the last read's other words, where an expression uses them (gmem_vec[k]), in temporaries of
    their own (added to new); a run that reads them before its first read is refused."""
    out, at, names = [], None, {}
    for l in lines:
        m = _LOAD.match(l)
        if m and m[3].endswith("V4") and "gmem_vec" not in l:
            out.append(l)
            at, names = len(out), {}
            continue
        if "gmem_vec" not in l or _VEC.match(l):
            out.append(l)
            if re.search(r"LoadMultiRawV4", l):
                at = None
            continue
        if at is None or "LoadMultiRaw" in l or re.search(r"gmem_vec\[[^012]", l):
            raise Refused("words of a read in a form of their own: %s" % l.strip()[:80])

        def word(c):
            if c not in names:
                names[c] = "o2n_bv%d" % (len(new) + 1)
                new.append(names[c])
                out.insert(at, "    %s = uintBitsToFloat(gmem_vec[%s]);" % (names[c], c))
            return names[c]
        l = re.sub(r"uintBitsToFloat\(gmem_vec\[([012])\]\)", lambda x: word(x[1]), l)
        out.append(re.sub(r"gmem_vec\[([012])\]", lambda x: "floatBitsToUint(%s)" % word(x[1]), l))
    return out


class Stmt:
    __slots__ = ("lines", "reads", "writes", "cls", "load", "outs", "deps", "n", "mem")

    def __init__(self, lines, reads, writes, cls):
        self.lines, self.reads, self.writes, self.cls = lines, reads, writes, cls
        self.load, self.outs, self.deps, self.n, self.mem = None, None, set(), 0, False


def _statements(lines, types):
    """The run's statements. cls: 0 pure, 1 reads memory, 2 writes the wrapper's own memory, 3 anything else."""
    res, i = [], 0
    while i < len(lines):
        l = lines[i]
        m = _LOAD.match(l)
        if m and m[2] in types:
            args = split_args(m[4])
            trees = [oh.parse(a) for a in args]
            calls = set()
            for t in trees:
                _calls(t, calls)
            if len(args) != 2 or calls - set(oh._PURE) - _PURE_OWN :
                raise Refused("a read's address: %s" % l.strip()[:80])
            s = Stmt([l], {t for x in trees for t in oh._temps(x, []) if t in types}, {m[2]}, 1)
            s.mem = any(_memory(t) for t in trees)  # its address reads memory, or a name that is not a temporary
            outs = [m[2], None, None, None]
            extra = []
            if m[3].endswith("V4"):
                while i + 1 < len(lines) and _VEC.match(lines[i + 1]):
                    v = _VEC.match(lines[i + 1])
                    c = int(v[2]) + 1
                    if outs[c] is not None:
                        extra.append(lines[i + 1].replace(v[0].strip(), "%s = %s;" % (v[1], outs[c])))
                    else:
                        outs[c] = v[1]
                    i += 1
            s.writes |= {o for o in outs if o}
            s.load = (m[3], args[0], args[1])
            s.outs = outs
            res.append(s)
            for x in extra:
                w, r = re.findall(r"\w+", x)[:2]
                res.append(Stmt([x], {r}, {w}, 0))
            i += 1
            continue
        if "gmem_vec" in l or re.search(r"\bLoadMultiRaw", l):
            raise Refused("a read in a form of its own: %s" % l.strip()[:80])
        a = oh._ASSIGN.match(l)
        names = {t for t in re.findall(r"\b\w+\b", l) if t in types}
        if _DECL.match(l):
            res.append(Stmt([l], set(), set(), 3))
        elif a and a[2] in types:
            try:
                tree = oh.parse(a[3])
            except ValueError:
                tree = None
            calls = _calls(tree, set()) if tree else None
            if tree is None or calls - set(oh._PURE) - _PURE_OWN:
                res.append(Stmt([l], names, names, 3))
            else:
                res.append(Stmt([l], {t for t in oh._temps(tree, []) if t in types}, {a[2]}, 1 if _memory(tree) else 0))
        elif _OWN_WRITE.match(l):
            res.append(Stmt([l], names, set(), 2))
        else:
            res.append(Stmt([l], names, names, 3))
        i += 1
    return res


def _link(ss):
    wrote, read = {}, {}
    last3, since = None, []
    lastw = None
    for n, s in enumerate(ss):
        s.n = n
        for t in s.reads:
            if t in wrote:
                s.deps.add(wrote[t])
        for t in s.writes:
            if t in wrote:
                s.deps.add(wrote[t])
            s.deps |= read.get(t, set())
        for t in s.writes:
            wrote[t] = n
            read[t] = set()
        for t in s.reads - s.writes:
            read.setdefault(t, set()).add(n)
        if s.cls == 3:  # after all since the last such line
            s.deps |= set(since)
            if last3 is not None:
                s.deps.add(last3)
            last3, since, lastw = n, [], None
        elif s.cls:
            if last3 is not None:
                s.deps.add(last3)
            # Own writes keep their order, and other reads of memory their place among them; a raw read passes.
            if s.cls == 2 or not s.load or s.mem:
                if lastw is not None:
                    s.deps.add(lastw)
            if s.cls == 2:
                s.deps |= {k for k in since if ss[k].cls == 1 and (not ss[k].load or ss[k].mem)}
                lastw = n
            since.append(n)
        s.deps.discard(n)


def _key(s):
    """Reads of one kind into one buffer: by the temporaries that hold the address's high word."""
    return s.load[0], tuple(sorted(set(re.findall(r"temp_\d+", re.sub(r"\(uint\(.*?\) < .*?\? 1 : 0\)|"
                                                                      r"Helper_MultiplyHighU32\(uint\(\w+\), \w+\)", "",
                                                                      s.load[2])))))


def _schedule(ss, most, early=True):
    """The run's lines with its raw reads in batches of at most most; (lines, reads batched, batches)."""
    done, out = set(), []
    left = {}  # temporary -> statements still to read it
    for s in ss:
        for t in s.reads:
            left[t] = left.get(t, 0) + 1
    batched = batches = 0

    def emit(s):
        done.add(s.n)
        for t in s.reads:
            left[t] -= 1

    def closure(s):
        seen, todo = set(), [s.n]
        while todo:
            for d in ss[todo.pop()].deps:
                if d not in done and d not in seen:
                    seen.add(d)
                    todo.append(d)
        return seen

    def eager():
        """What the last reads made ready and that ends a value's life; not what a later read's address is
        made of: that waits for its read, or every address would be held at once."""
        again = True
        later = set()
        for s in ss:
            if s.load and s.n not in done:
                later |= closure(s)
        while again:
            again = False
            for s in ss:
                if s.n in done or s.n in later or s.load or s.cls == 3 or not s.deps <= done:
                    continue
                if s.reads and (early or any(left[t] == 1 for t in s.reads)):
                    out.extend(s.lines)
                    emit(s)
                    again = True

    loads = [s for s in ss if s.load]
    while True:
        todo = [s for s in loads if s.n not in done]
        if not todo:
            break
        free = [(s, closure(s)) for s in todo]
        free = [(s, c) for s, c in free if not any(ss[k].load for k in c)]
        k0 = _key(free[0][0])
        take = [(s, c) for s, c in free if _key(s) == k0][:most[k0[0]]]
        need = set().union(*(c for _s, c in take))
        # No line of the unknown kind may be pulled ahead of a read that was before it: deps hold that.
        for n in sorted(need):
            out.extend(ss[n].lines)
            emit(ss[n])
        got = [s for s, _c in take]
        if len(got) == 1:
            s = got[0]
            out.append("    %s = %s(%s, %s);" % (s.outs[0], s.load[0], s.load[1], s.load[2]))
            out += ["    %s = uintBitsToFloat(gmem_vec[%d]);" % (o, c - 1) for c, o in enumerate(s.outs) if c and o]
        else:
            four = k0[0].endswith("V4")
            args = []
            for s in got:
                args += [s.load[1], s.load[2]]
            for s in got:
                args += [s.outs[0]] + ([o or "o2n_rbx" for o in s.outs[1:]] if four else [])
            out.append("    o2n_rb%d_%d(%s);" % (4 if four else 1, len(got), ", ".join(args)))
            batched += len(got)
            batches += 1
        for s in got:
            emit(s)
        eager()
    for s in ss:
        if s.n not in done:
            out.extend(s.lines)
    return out, batched, batches


def _symbolic(lines, types, ids):
    """As o2n_hoist._symbolic, with a raw read a value of its address and of the writes it is after."""
    env, events, own = {}, [], []

    def intern(x):
        return ids.setdefault(x, len(ids))

    def ev(n):
        k = n.kind
        if k == "num":
            return intern(("num", n.val))
        if k == "id":
            if n.val in types:
                return env.get(n.val) if n.val in env else intern(("start", n.val))
            if _CONST.fullmatch(n.val):
                return intern(("const", n.val))
            return intern(("state", n.val, len(events), len(own)))
        if k == "." and oh._uniform(n):
            return intern(("uniform", n.key()))
        kids = tuple(ev(c) for c in n.kids)
        if k in (".", "[]"):
            return intern(("state", k, n.val, kids, len(events), len(own)))
        return intern((k, n.val, kids))

    def raw(kind, a, b, outs):
        v = (kind, ev(oh.parse(a)), ev(oh.parse(b)), len(events))
        return [(o, intern(("raw", c) + v)) for c, o in enumerate(outs) if o and o != "o2n_rbx"]

    vec = None
    for l in lines:
        m = _LOAD.match(l)
        if m and m[2] in types:
            a, b = split_args(m[4])
            got = raw(m[3], a, b, [m[2]])
            vec = (m[3], ev(oh.parse(a)), ev(oh.parse(b)), len(events)) if m[3].endswith("V4") else vec
            env.update(got)
            continue
        m = _VEC.match(l)
        if m:
            if vec is None:
                return None
            env[m[1]] = intern(("raw", int(m[2]) + 1) + vec)
            continue
        m = _CALL.match(l)
        if m:
            four, n, args = m[1] == "4", int(m[2]), split_args(m[3])
            w = 4 if four else 1
            if len(args) != n * (2 + w):
                return None
            got = []
            for i in range(n):
                got += raw(LOADS[four], args[2 * i], args[2 * i + 1], args[2 * n + w * i:2 * n + w * (i + 1)])
            if len({o for o, _v in got}) != len(got):
                return None
            env.update(got)
            continue
        m = oh._ASSIGN.match(l)
        tree = None
        if m and m[2] in types:
            try:
                tree = oh.parse(m[3])
            except ValueError:
                tree = None
        if tree is not None and not _calls(tree, set()) - set(oh._PURE) - _PURE_OWN:
            v = ev(tree)
            # A copy of a component read twice.
            env[m[2]] = v
            continue
        names = [w for w in re.findall(r"\b\w+\b", l) if w in types]
        read = tuple(env.get(w, intern(("start", w))) for w in names)
        if _OWN_WRITE.match(l):
            own.append((l.strip(), read, len(events)))
            continue
        events.append((l.strip(), read, len(own)))
        for w in names:
            env[w] = intern(("effect", len(events), w))
    return events, own, env


def verify(old, new, types, ids):
    a, b = _symbolic(old, types, ids), _symbolic(new, types, ids)
    if a is None or b is None:
        return "a batch that cannot be read"
    if a[0] != b[0] or a[1] != b[1]:
        return "the lines with effects differ"
    for k in set(a[2]) | set(b[2]):
        start = ids.setdefault(("start", k), len(ids))
        if a[2].get(k, start) != b[2].get(k, start):
            return "%s differs" % k
    return None


def _helpers(glsl, used):
    """The functions of the batches, in front of the shader's own helpers' bodies."""
    m = re.search(r"uint o2n_h = (\w+)\.data\[\(o2n_c & 0x1FFFu\) \* 8u \+ 7u\];", glsl)
    if not m:
        raise Refused("no raw helper of flat_raw's form")
    tab = m[1]
    t = """// Ounce2NX (o2n_batch.py): the range of the last batch: start, bytes (0: none), and what to add.
uint o2n_rb_s0 = 0u, o2n_rb_s1 = 0u, o2n_rb_z = 0u, o2n_rb_d0 = 0u, o2n_rb_d1 = 0u;
float o2n_rbx;
void o2n_rb_find(uint a0, uint a1)
{
    uint c = a1 << 11 | a0 >> 21;
    uint h = TAB.data[(c & 0x1FFFu) * 8u + 7u];
    bool k = h >> 17 == (c >> 13) + 1u && a1 < 0x20000u;
    uint i = k ? h & 0x1FFFu : 0u;
    uint s = k ? (1u << (h >> 13 & 15u)) >> 1 : 4096u;
    for (; s != 0u; s >>= 1)
    {
        uint n = i + s;
        uint t = TAB.data[n * 8u + 1u];
        uint u = TAB.data[n * 8u];
        i = t < a1 || t == a1 && u <= a0 ? n : i;
    }
    o2n_rb_s0 = TAB.data[i * 8u];
    o2n_rb_s1 = TAB.data[i * 8u + 1u];
    uint e0 = TAB.data[i * 8u + 2u];
    uint e1 = TAB.data[i * 8u + 3u];
    o2n_rb_d0 = TAB.data[i * 8u + 4u];
    o2n_rb_d1 = TAB.data[i * 8u + 5u];
    o2n_rb_z = e1 - o2n_rb_s1 - (e0 < o2n_rb_s0 ? 1u : 0u) == 0u ? e0 - o2n_rb_s0 : 0u;
}
bool o2n_rb_in(uint a0, uint a1)
{
    return a0 - o2n_rb_s0 < o2n_rb_z && a1 - o2n_rb_s1 == (a0 < o2n_rb_s0 ? 1u : 0u);
}
uvec2 o2n_rb_at(uint a0, uint a1)
{
    uint l = a0 + o2n_rb_d0;
    return uvec2(l, a1 + o2n_rb_d1 + (l < a0 ? 1u : 0u));
}
""".replace("TAB", tab)
    for four, n in sorted(used):
        R = range(n)
        par = ["int a%d, int b%d" % (i, i) for i in R]
        par += [("out int r%d, out float x%d, out float y%d, out float z%d" % (i, i, i, i)) if four else "out int r%d" % i
                for i in R]
        test = " && ".join("o2n_rb_in(uint(a%d), uint(b%d))" % (i, i) for i in R)
        L = ["void o2n_rb%d_%d(%s)" % (4 if four else 1, n, ", ".join(par)), "{",
             "    bool k = %s;" % test, "    if (!k)", "    {", "        o2n_rb_find(uint(a0), uint(b0));",
             "        k = %s;" % test, "    }", "    if (k)", "    {"]
        for i in R:
            L.append("        uvec2 p%d = o2n_rb_at(uint(a%d), uint(b%d));" % (i, i, i))
        for i in R:
            L.append("        %s v%d = %s(p%d);" % ("uvec4" if four else "uint", i, "o2nGlobalLoad4" if four else "o2nGlobalLoad", i))
        for i in R:
            L.append("        r%d = int(v%d%s);" % (i, i, ".x" if four else ""))
            if four:
                L += ["        %s%d = uintBitsToFloat(v%d.%s);" % (o, i, i, c) for o, c in zip("xyz", "yzw")]
        L += ["    }", "    else", "    {", "        for (int i = 0; i < %d; i++)" % n, "        {"]

        def pick(v):
            e = "%s%d" % (v, n - 1)
            for i in reversed(range(n - 1)):
                e = "i == %d ? %s%d : %s" % (i, v, i, e)
            return e
        L += ["            int a = %s;" % pick("a"), "            int b = %s;" % pick("b"),
              "            int v = %s(a, b);" % LOADS[four]]
        for i in R:
            s = "r%d = v;" % i
            if four:
                s += " x%d = uintBitsToFloat(gmem_vec[0]); y%d = uintBitsToFloat(gmem_vec[1]); z%d = uintBitsToFloat(gmem_vec[2]);" % (i, i, i)
            L.append("            if (i == %d) { %s }" % (i, s))
        L += ["        }", "    }", "}"]
        t += "\n".join(L) + "\n"
    return t


def batch(glsl, most4=8, most1=8):
    """(glsl with its raw reads in batches, facts)."""
    lines = glsl.split("\n")
    facts = {"reads": 0, "batches": 0, "alone": 0, "refused": []}
    used = set()
    for _name, a, e in reversed(oh._functions(lines)):
        types = _names(lines)
        ids, fresh = {}, []
        for run in reversed(oh._runs(lines, a + 1, e)):
            old = lines[run[0]:run[-1] + 1]
            if sum(bool(_LOAD.match(l)) for l in old) < 2:
                facts["alone"] += sum(bool(_LOAD.match(l)) for l in old)
                continue
            mine = []
            try:
                mine = list(fresh)
                old = _loose(old, mine)
                types.update({x: "float" for x in mine})
                ss = _statements(old, types)
                _link(ss)
                new, n, b = _schedule(ss, {"LoadMultiRaw": most1, "LoadMultiRawV4": most4})
            except (Refused, ValueError) as x:
                facts["refused"].append(str(x))
                continue
            why = verify(old, new, types, ids)
            if why:
                facts["refused"].append(why)
                continue
            if not b:
                continue
            fresh = mine
            facts["reads"] += n
            facts["batches"] += b
            facts["alone"] += sum(bool(_LOAD.match(l)) for l in new)
            used |= {(m[1] == "4", int(m[2])) for m in map(_CALL.match, new) if m}
            lines[run[0]:run[-1] + 1] = new
        lines[a + 1:a + 1] = ["    precise float %s;" % x for x in fresh]
    if not used:
        return glsl, facts
    # Where the first of the shader's own functions that can use them starts.
    at = min(i for i, l in enumerate(lines) if re.match(r"^void (?:%s)\(\)$" % "|".join(oh.FUNCTIONS), l))
    lines[at:at] = _helpers(glsl, used).rstrip("\n").split("\n")
    return "\n".join(lines), facts
