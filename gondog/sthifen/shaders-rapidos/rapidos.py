#!/usr/bin/env python3
"""Hace, desde TU copia del juego, los mismos shaders con los que se prueba este port. No trae nada del juego.

uso: rapidos.py --extraccion DIR --salida DIR [--base shaders.fix.pack] [--trabajo DIR] [-j N]

--extraccion  lo que dejo o2n_shextract.py cuando hiciste tu shaders.pack (tiene shaders.tsv y parts/)
--base        opcional: un shaders.fix.pack tuyo; lo que no esta en la receta se copia de ahi
--salida      donde queda el shaders.fix.pack nuevo. Es data de tu juego: no lo compartas
Las herramientas se preparan antes con ./preparar.sh
"""
import argparse, collections, concurrent.futures as cf, gzip, hashlib, json, shutil, subprocess, time
from pasos import *
NUESTRO = os.path.join(REPO, "external", "bin", "o2n-uam")
BOOST = os.path.join(AQUI, "boost", "external", "bin", "o2n-uam")
XLATE = os.path.join(REPO, "external", "xlate", "o2n_xlate.dll")
SHB = os.path.join(REPO, "tools", "shaders", "o2n_shbuild.py")
MALLAS = " light-step hoist"


def constructor(op, perfil, claves, dest, uam, pack=None):
    lista = dest + ".txt"; open(lista, "w").write("\n".join(claves) + "\n"); os.makedirs(dest, exist_ok=True)
    r = subprocess.run([sys.executable, SHB, "--profile", perfil, "--keys", lista, "--uam", uam, "--xlate", op.xlate, "-j", str(op.j)]
                       + (["--pack", pack] if pack else []) + [op.extraccion, dest], capture_output=True, text=True)
    open(dest + ".log", "w").write(r.stdout + r.stderr)
    return r


def uno(a):
    fila, gl, tmp, nuestro, boost = a; k, st, paso, modo, sha, _ = fila
    p = os.path.join(gl, k)
    if not os.path.exists(p + ".json"): return k, None, "sin traduccion"
    try:
        with gzip.open(p + ".glsl.gz", "rt") as f: g = f.read()
        d = compila(nuestro, boost, st, fuente(paso, g), modo, os.path.join(tmp, k), paso)
        if not d or not sp.valid_dksh(d): return k, None, "no compila"
        with open(p + ".json") as f: e = sp.entry(json.load(f), d)[0]
        if sha != "-" and hashlib.sha256(d).hexdigest()[:16] != sha: return k, e, "distinto"
        return k, e, "igual" if fila[5] == "=" else "equivalente"
    except Exception as x: return k, None, "%s: %s" % (type(x).__name__, str(x)[:80])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for x in ("extraccion", "salida"): ap.add_argument("--" + x, required=True)
    ap.add_argument("--base")
    ap.add_argument("--trabajo"); ap.add_argument("--nada", help=argparse.SUPPRESS); ap.add_argument("--nuestro", default=NUESTRO); ap.add_argument("--boost", default=BOOST); ap.add_argument("--xlate", default=XLATE)
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 3) - 2)); op = ap.parse_args()
    for p, q in ((op.nuestro, "./preparar.sh"), (op.boost, "./preparar.sh"), (op.xlate, "./preparar.sh"), (os.path.join(op.extraccion, "shaders.tsv"), "--extraccion"), (op.base or op.nuestro, "--base")):
        if not os.path.exists(p): sys.exit("Falta %s (revisa %s)" % (p, q))
    os.makedirs(op.salida, exist_ok=True); fin = os.path.join(op.salida, "shaders.fix.pack")
    if op.base and os.path.exists(fin) and os.path.samefile(fin, op.base): sys.exit("--salida tiene que ser otra carpeta: ahi esta tu --base")
    T = os.path.abspath(op.trabajo or os.path.join(op.salida, "trabajo")); tmp = T + "/tmp"; os.makedirs(tmp, exist_ok=True); op.extraccion = os.path.abspath(op.extraccion); t0 = time.time()
    def di(s): print("[%3d s] %s" % (time.time() - t0, s), flush=True)
    filas = [l.rstrip("\n").split("\t") for l in open(os.path.join(AQUI, "receta.tsv")) if l[0] != "#"]
    hay = {l.split("\t", 1)[0] for l in open(os.path.join(op.extraccion, "shaders.tsv"))}
    falta = [f[0] for f in filas if f[0] not in hay]
    if len(falta) > len(filas) // 2: sys.exit("Tu copia no tiene %d de %d shaders de la receta: casi seguro es otra version del juego." % (len(falta), len(filas)))
    filas = [f for f in filas if f[0] in hay]
    base = sp.read_pack(op.base)[0] if op.base else {}; di("base: %d shaders; receta: %d (%d no estan en tu copia)" % (len(base), len(filas), len(falta)))
    # perfil del juego, con la lista de mallas de una sonda de la prueba 80
    perfil = T + "/perfil"; shutil.rmtree(perfil, ignore_errors=True); shutil.copytree(os.path.join(REPO, "games", "oot-test"), perfil)
    ini = open(perfil + "/shaders.ini").read(); assert ini.count(MALLAS) == 1
    open(perfil + "/shaders.ini", "w").write(re.sub(r"(?m)^maxregs = .*$", "", ini.replace(MALLAS, " light-step")))
    shutil.copy(os.path.join(REPO, "gondog", "sthifen", "prueba80", "one-probe-80.txt"), perfil + "/one-probe.txt")
    nada = op.nada or T + "/solo-traducir.sh"
    if not op.nada: open(nada, "w").write("#!/bin/sh\nexit 1\n"); os.chmod(nada, 0o755)
    di("traduciendo..."); constructor(op, perfil, [f[0] for f in filas], T + "/glsl", nada)
    def tanda(fs, gl):
        c = collections.Counter(); mal = []; n = 0
        with cf.ProcessPoolExecutor(op.j) as ex:
            for k, e, q in ex.map(uno, [(f, gl, tmp, op.nuestro, op.boost) for f in fs], chunksize=8):
                n += 1; c[q if e else "fallo"] += 1
                if e: base[k] = e
                else: mal.append((k, q))
                if n % 2000 == 0: di("  %d de %d" % (n, len(fs)))
        return c, mal
    di("compilando %d shaders..." % len(filas)); c, mal = tanda(filas, T + "/glsl/glsl")
    if mal:
        # textureSize sobre una textura 3D: el constructor lo arregla solo si ve el error del compilador
        s = {k for k, _ in mal}; constructor(op, perfil, sorted(s), T + "/otra", op.nuestro)
        c2, mal = tanda([f for f in filas if f[0] in s], T + "/otra/glsl"); c["fallo"] = 0; c += c2
    di("mallas..."); ms = [l.split()[0] for l in open(os.path.join(AQUI, "mallas.txt"))]
    mp = T + "/mallas.pack"; r = constructor(op, perfil, [k for k in ms if k in hay], T + "/mallas", op.nuestro, mp)
    if not os.path.exists(mp): sys.exit("Las mallas fallaron; mira %s\n%s" % (T + "/mallas.log", (r.stdout + r.stderr)[-600:]))
    m, _ = sp.read_pack(mp)
    mr = {l.split()[0].lower(): l.split()[1] for l in open(perfil + "/maxregs.txt") if l.strip() and l[0] != "#"}; quietas = 0
    for k in m: # las que mueven hojas con el viento, quietas
        p = T + "/mallas/mesh/out/glsl/" + k + ".glsl"
        g = malla_quieta(open(p).read()) if os.path.exists(p) else None
        if not g: continue
        if k in mr: os.environ["O2N_UAM_MAXREG"] = mr[k]
        d = compila(op.nuestro, op.boost, "cs", g, "rapido", tmp + "/" + k); os.environ.pop("O2N_UAM_MAXREG", None)
        if not d or not sp.valid_dksh(d): sys.exit("La malla %s no compila sin viento." % k)
        m[k] = m[k][:len(m[k]) - len(sp.entry_dksh(m[k]))] + d; quietas += 1
    base.update(m); di("mallas quietas: %d" % quietas)
    ks = sorted(base, key=lambda k: int(k, 16)); sp.write_part(fin, ks, [base[k] for k in ks])
    chk, _ = sp.read_pack(fin); malos = sum(not sp.valid_dksh(sp.entry_dksh(v)) for v in chk.values())
    di("listo: %s, %d shaders, %d MB" % (fin, len(chk), os.path.getsize(fin) >> 20))
    print("  identicos byte a byte a los de la receta: %d; equivalentes: %d; distintos: %d; no salieron: %d; mallas: %d; dañados: %d" % (c["igual"], c["equivalente"], c["distinto"], len(mal), len(m), malos))
    for k, q in mal[:10]: print("   ", k, q)
    if malos: sys.exit("Hay shaders dañados: no lo uses.")
if __name__ == "__main__": main()
