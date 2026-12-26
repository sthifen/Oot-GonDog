"""Uso interno: busca que receta reproduce byte a byte cada shader de un pack ya jugado. Escribe receta.tsv."""
import collections, concurrent.futures as cf, gzip, hashlib, json, os, sys
from pasos import *
PACK, GL, NUESTRO, BOOST, TMP, MODO98 = sys.argv[1:7]
P = sp.read_pack(PACK)[0]; M = json.load(open(MODO98))
def uno(f):
    k = f[:16]; j = json.load(open(GL + "/" + k + ".json")); e = P[k]; want = sp.entry_dksh(e); g = gzip.open(GL + "/" + f, "rt").read(); st = j["stage"]; b = TMP + "/" + k
    prueba = ([("plano", M[k])] if k in M else []) + [("plano", "rapido"), ("limpio", "rapido")] + {"cs": [("sonda", "rapido"), ("hojas", "rapido"), ("hojas", "normal")], "vs": [("vertice", "normal"), ("vertice", "rapido")]}.get(st, []) + [("igual", "normal"), ("plano", "normal"), ("igual", "rapido")]
    for paso, modo in prueba:
        try: d = compila(NUESTRO, BOOST, st, fuente(paso, g), modo, b)
        except Exception: continue
        if d == want:
            return k, (st, paso, modo, hashlib.sha256(d).hexdigest()[:16]) if sp.entry(j, d)[0] == e else "enlaces"
    return k, "no sale"
if __name__ == "__main__":
    fs = sorted(x for x in os.listdir(GL) if x.endswith(".gz") and x[:16] in P); os.makedirs(TMP, exist_ok=True)
    with cf.ProcessPoolExecutor(6) as ex: r = list(ex.map(uno, fs, chunksize=16))
    ok = [x for x in r if not isinstance(x[1], str)]
    with open(os.path.join(AQUI, "receta.tsv"), "w") as o:
        o.write("# shader\tetapa\tpaso\tcompilador\tsha256 del resultado\n")
        for k, x in ok: o.write("\t".join((k,) + x) + "\n")
    print(len(fs), "probados;", len(ok), "identicos;", collections.Counter(x[1] for x in r if isinstance(x[1], str)))
    print(collections.Counter(x[1][1:3] for x in ok).most_common())
    print("no salen:", [x[0] for x in r if isinstance(x[1], str)][:20])
