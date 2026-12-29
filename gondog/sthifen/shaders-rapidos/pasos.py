"""Los pasos que convierten el GLSL traducido de un shader en su version rapida. Los usan rapidos.py y crear_receta.py."""
import collections, os, re, struct, subprocess, sys, types
AQUI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(AQUI, "..", "..", ".."))
sys.path[:0] = [os.path.join(REPO, "tools", "host"), os.path.join(REPO, "tools", "shaders")]
import o2n_mesh as om, o2n_probe as op3, o2n_rawflat as rf, o2n_shpack as sp, o2n_stillwind as sw  # noqa: E402

_op = os.path.join(REPO, "tools", "shaders", "o2n_probe.py")
_s = open(_op).read()
assert _s.count("len(js) < 3") == 1
op = types.ModuleType("o2n_probe_uno"); op.__file__ = _op
exec(_s.replace("len(js) < 3", "len(js) < 1"), op.__dict__)

ETAPA = {"vs": "vert", "ps": "frag", "cs": "comp"}
_F = dict(O2N_UAM_FAST="1", UAM_RA_RETRIES="16")
MODOS = {"o": _F, "fo": dict(_F, UAM_FLAT="1")}
for _n in (48, 80, 96, 112):
    MODOS["p%d" % _n] = dict(_F, UAM_NOPRE="1", UAM_PRE="1", UAM_PRE_LIMIT=str(_n))
    MODOS["f%d" % _n] = dict(MODOS["p%d" % _n], UAM_FLAT="1")
SET = re.compile(r"^(\s*)(temp_\d+) = (.+);$"); NM = re.compile(r"\btemp_\d+\b")


def plano(g):
    n = sum(1 for l in g.split("\n") if om._FR_HEAD.match(l))
    if n:
        f, d = om.flat_raw(om.compact_raw(g))
        if d == n:
            g = f
    return g


def limpio(g):
    return om.pure_flush(plano(g))[0]


def _listo(g):
    """Junta la suma de los 8 pesos y baja lo que lee sondas antes del ultimo peso."""
    head, body = g.split("void main()\n{\n"); L = body.split("\n"); end = L.index("}"); tail = L[end:]; L = L[:end]
    L, decl = op._named(L); d = {}; c = {}; w = {}
    for i, l in enumerate(L):
        s = SET.match(l)
        if s: d[s[2]] = s[3]; c[s[2]] = c.get(s[2], 0) + 1; w[s[2]] = i
    flag = lambda v: c.get(v) == 1 and "9.99999975E-06 : 1.0" in d[v] and "bitfieldExtract" in d[v]
    def expand(e, n=0):
        r = []
        for t in NM.findall(e):
            if flag(t): r.append(t)
            elif n < 4 and c.get(t) == 1 and re.fullmatch(r"[\s()+]*(?:temp_\d+[\s()+]*)+", d[t]): r += expand(d[t], n + 1)
            else: return r + ["?"]
        return r
    hit = [(v, expand(e[7:-1])) for v, e in d.items() if e.startswith("1.0 / (") and c[v] == 1]
    hit = [(v, x) for v, x in hit if len(x) == 8 and len(set(x)) == 8 and "?" not in x]
    assert len(hit) == 1, "sin las 8 sondas"
    v, ws = hit[0]; i = w[v]; L[i] = SET.match(L[i])[1] + v + " = 1.0 / (" + " + ".join(ws) + ");"
    last = max(w[x] for x in ws); need = set(); st = list(ws)
    while st:
        t = st.pop()
        if t in need: continue
        need.add(t)
        if t in d: st += NM.findall(d[t])
    first = min(w[t] for x in ws for t in NM.findall(d[x]) if "LoadMultiRaw(" in d.get(t, ""))
    rows = set(); out = []; down = []
    for n, l in enumerate(L):
        s = SET.match(l)
        if first <= n <= last:
            assert s; t = s[2]
            if "LoadMultiRawV4" in l or "gmem_vec" in l: assert t not in need; rows.add(t)
            elif set(NM.findall(s[3])) & rows: assert t not in need and c[t] == 1; rows.add(t); down.append(l); continue
        out.append(l)
        if n == last: out += down
    return head + "void main()\n{\n" + "\n".join(decl + out + tail), v


def _semilla(h, v):
    L = h.split("void main()\n{\n")[1].split("\n"); d = {}; c = collections.Counter()
    for l in L:
        s = SET.match(l)
        if s: d[s[2]] = s[3]; c[s[2]] += 1
    at = next(n for n, l in enumerate(L) if l.strip().startswith(v + " = "))
    for l in L[at:]:
        m = re.match(r"\s*cp_s\d\.data\[int\(uint\((temp_\d+)(?: \+ \d+)?\) >> 2\)\] = ", l)
        if m:
            t = m[1]
            for _ in range(4):
                x = c[t] == 1 and re.match(r"^(temp_\d+) (?:\*|\+) (?:0x[0-9A-Fa-f]+|\d+)(?: \+ \d+)?$", d[t])
                if not x: break
                t = x[1]
            if t != m[1] and c[t] == 1: return t
    return None


def una_sonda(g):
    h, v = _listo(g); s = _semilla(h, v)
    p, _ = op.one_probe(h.replace("void main()", "void o2n_mesh_body()"), [s] if s else [], **({} if s else dict(largest=True)))
    return limpio(p.replace("void o2n_mesh_body()", "void main()"))


def hojas(g):
    """Plantas quietas, hasta un cuarto de la distancia, 22 % del pasto y 20 % de las hojas lejanas (prueba36)."""
    t, n, _, _ = sw.still(g, 0.25)
    assert n, "no es de las plantas"
    return sw.fewer_leaves(sw.thin(t, 0.22)[0], 0.2)[0]


def sonda_vertice(g):
    """La luz de los modelos: 1 sonda por vertice en vez de 8 (prueba80)."""
    assert "LoadMultiRawV4" in g
    t = op3.one_probe(g.replace("void main()", "void o2n_mesh_body()"), [], largest=True)[0].replace("void o2n_mesh_body()", "void main()")
    return rf.flat_text(t)[0] or t


RELOJ = "vp_c3.data[20].y"
# Los otros tres relojes de la escena (fases que dan vueltas) y el segundo de la vista: 117 de las 171 telas los usan ademas.
# c6.data[38].x es la velocidad del viento, que tambien cambia sola.
RELOJES = re.compile(r"vp_c6\.data\[42\]\.[xyz]|vp_c6\.data\[38\]\.x|vp_c3\.data\[20\]\.[yz]")


CAMPO = re.compile(r"( = textureLod\(vp_t_tcb_\w+, [^;]*vp_c6\.data\[36\][^;]*, 0\.0\)\.xy);")


# Hojas de enredadera: cada una aletea cinco veces por segundo (reloj * 31.4159279) con su propia fase. Es otra formula,
# sin textura; otras 19 usan el segundo reloj y la velocidad del viento. El peso de la hoja es in_attr12.z.
ALETEO = re.compile(r"^(\s*temp_\d+ = )[^;]*vp_c5\.data\[19\]\.y \* in_attr12\.z;", re.M)


def tela(g):
    """Telas, banderas, cuerdas y faroles quietos: el vertice se corre segun un campo de viento centrado en la camara y una
    textura o un seno que avanzan con el reloj; a pocos cuadros por segundo eso brinca. Se quitan los dos (sin viento el
    shader ya da reposo). None si el reloj mueve otra cosa (carne que late, algo que flota)."""
    if ("31.4159279" in g and "7.85398197" in g) or ("ceil(vp_c5.data[18].w)" in g and "vp_c6.data[42].z" in g):
        g, n = ALETEO.subn(r"\g<1>0.0;", g); assert n == 1, "el aleteo no esta como se espera"
        return RELOJES.sub("0.0", CAMPO.sub(r"\1 * vec2(0.0);", g))
    if CAMPO.search(g): return RELOJES.sub("0.0", CAMPO.sub(r"\1 * vec2(0.0);", g))
    if RELOJ not in g: return None
    dep = set()
    for a, b in re.findall(r"(\S+) = ([^;]*);", g[g.index("void main"):]):
        if "textureLod(vp_t" in b: continue
        if RELOJ in b or any(t in dep for t in re.findall(r"temp_\d+", b)):
            dep.add(a)
            if not a.startswith("temp_"): return None
    return RELOJES.sub("0.0", g) if "textureLod(vp_t" in g else None


ONDAS = re.compile(r"(cp_c\d+)\.data\[7\]\.y, 403\.677948"); EMPUJE = re.compile(r"( = textureLod\(cp_t_tcb_8, [^;]*?data\[36\][^;]*, 0\.0\)\.xy);")


def malla_quieta(g):
    """Las mallas de vegetacion mas lejanas doblan las hojas ellas mismas, con la formula de los shaders de calculo:
    se quedan quietas con los mismos valores que da o2n_stillwind.py. None si la malla no tiene viento."""
    c = set(ONDAS.findall(g))
    if not c: return None
    assert len(c) == 1; c = c.pop(); g, n = EMPUJE.subn(r"\1 * vec2(0.0);", g); assert n == 1, "el empuje no esta como se espera"
    for e, v in (("y", "0.37"), ("x", "0.0"), ("z", "0.0"), ("w", "0.0")): g = g.replace("%s.data[7].%s" % (c, e), v)
    assert c + ".data[7]" not in g; return g


def tope(d, vueltas):
    """Los bucles que suman en un numero compartido (compare-swap) paran a las `vueltas` y no a 1048576: uno que no
    terminaba paraba la GPU 365 ms en la Caverna de los Dodongos (prueba130). Solo cambia ese numero en el modulo."""
    d = bytearray(d); at = []; cas = 0
    for i in range(0, len(d) - 7, 8):
        w = struct.unpack_from("<Q", d, i)[0]
        if i % 32 == 0: continue  # palabra de control
        cas += w >> 52 == 0xEEF
        if w >> 52 == 0x010 and w >> 20 & 0xFFFFFFFF == 1 << 20: at.append((i, w))
    assert at and len(at) == cas, "bucles de suma: %d topes, %d sumas" % (len(at), cas)
    for i, w in at: struct.pack_into("<Q", d, i, w & ~(0xFFFFFFFF << 20) | vueltas << 20)
    return bytes(d)


def fuente(paso, g):
    if paso.startswith("tope"): return plano(g)
    if paso == "hojas": return limpio(hojas(g))
    if paso.startswith("tela"):
        t = tela(g); assert t, "no es una tela"
        return sonda_vertice(t) if paso == "telavertice" else plano(t)
    if paso == "vertice": return sonda_vertice(g)
    if paso == "igual": return g
    return una_sonda(g) if paso == "sonda" else limpio(g) if paso == "limpio" else plano(g)


def compila(nuestro, boost, etapa, texto, modo, base, paso=""):
    """El modulo DKSH, o None. modo: 'rapido' (nuestro uam con --o2n-fast), 'normal' (sin eso) o uno de MODOS (uam de Ounce2NX-Boost)."""
    with open(base + ".glsl", "w", newline="\n") as f: f.write(texto)
    uam, op_, env = (nuestro, ["--o2n-fast"] if modo == "rapido" else [], {}) if modo in ("rapido", "normal") else (boost, [], MODOS[modo])
    r = subprocess.run([uam, "-s", ETAPA[etapa], *op_, "-o", base + ".dksh", base + ".glsl"], capture_output=True, env=dict(os.environ, **env), timeout=600)
    d = None
    if r.returncode == 0 and os.path.exists(base + ".dksh"):
        with open(base + ".dksh", "rb") as f: d = f.read()
    for x in (".glsl", ".dksh"):
        if os.path.exists(base + x): os.unlink(base + x)
    return tope(d, int(paso[4:])) if d and paso.startswith("tope") else d
