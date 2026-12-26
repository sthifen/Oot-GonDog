#!/usr/bin/env python3
"""comprimir_texturas.py <carpeta con las partes 0,1,2...> <carpeta de salida> [-j trabajos]

Quita de las texturas del juego los niveles que con texture_size = 128 nunca se dibujan, y de la
luz precalculada de los exteriores el nivel más fino (--sin-luz la deja como estaba).
Tus archivos no se modifican: en la carpeta de salida quedan SOLO las partes que cambian.
Linux, Python 3 con numpy, y unos 12 GB libres."""
import os
import shutil
import struct
import sys
import tempfile

os.environ["O2N_DIET_DRAWN"] = "128"
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../tools/romfs-prep"))
import o2n_romfs_prep as rp  # noqa: E402

P = rp.PART


def table(img):
    h = struct.unpack_from("<10Q", img.read(0, 0x50))
    fm, dm = bytearray(img.read(h[7], h[8])), img.read(h[3], h[4])
    ent, st = {}, [(0, "")]
    while st:
        d, p = st.pop()
        _, _, c, f = struct.unpack_from("<IIII", dm, d)
        while f != 0xFFFFFFFF:
            _, sib, off, size = struct.unpack_from("<IIQQ", fm, f)
            n = struct.unpack_from("<I", fm, f + 0x1C)[0]
            ent[p + fm[f + 0x20:f + 0x20 + n].decode()] = (f, off, size)
            f = sib
        while c != 0xFFFFFFFF:
            n = struct.unpack_from("<I", dm, c + 0x14)[0]
            st.append((c, p + dm[c + 0x18:c + 0x18 + n].decode() + "/"))
            c = struct.unpack_from("<I", dm, c + 4)[0]
    return h, fm, ent


ZONAS = ("HyruleField", "GerudoFortress", "GerudoValley", "DeathMountainTrail", "HountedWasteland",
         "DesertColossus", "ZoraRiver", "ZoraFountain", "SacredForestMeadow", "KokiriForest", "LostWood",
         "Graveyard", "KakarikoVillage", "HyruleCastle", "DeathMountainCrater", "Market")


def lights(romfs, ch):
    """Bake/Probe/Scene/<zona>/meta.bkprmb: por bloque, el nivel más fino que existe. 0 pasa a 1, como en
    las zonas del propio juego que no traen nivel 0; ese nivel ocupa casi toda la memoria de la luz."""
    db = rp.db
    db.zr.load_dicts(db.zsdic_of(romfs))
    k = 0
    base = os.path.join(romfs, "Bake/Probe/Scene")
    for z in sorted(os.listdir(base)) if os.path.isdir(base) else []:
        p = os.path.join(base, z, "meta.bkprmb.zs")
        if not z.startswith(ZONAS) or not os.path.isfile(p):
            continue
        old = open(p, "rb").read()
        m = bytearray(db.zr.unzs(old))
        w = struct.unpack("<%dI" % (len(m) // 4), m)
        n = w[8] * w[9] * w[10]
        if w[0] != 2 or w[11] != 32 or len(m) != 128 + 16 * n \
                or any(w[i] > 5 or any(w[i + 1:i + 4]) for i in range(32, len(w), 4)):
            print("  luz de %s: no es como se espera, se deja" % z)
            continue
        fine = [i for i in range(32, len(w), 4) if w[i] == 0]
        if not fine:
            continue
        for i in fine:
            struct.pack_into("<I", m, 4 * i, 1)
        struct.pack_into("<I", m, 64, 8)
        new = min((db.zs_like(old, bytes(m), v)[0] for v in (19, 15, 11, 10, 8, 7, 6, 3)), key=len)
        assert db.zr.unzs(new) == bytes(m)
        q = os.path.join(ch, os.path.relpath(p, romfs))
        os.makedirs(os.path.dirname(q), exist_ok=True)
        with open(q, "wb") as f:
            f.write(new)
        k += 1
    print("  luz: %d zonas" % k)
    return k


def al(x):
    return (x + 15) & ~15


def spans(o, n):
    return range(o // P, (o + max(n, 1) - 1) // P + 1)


def write(img, src, ch, out):
    h, fm, ent = table(img)
    data = h[9]
    new = {}
    for dp, _d, fs in os.walk(ch):
        for x in fs:
            q = os.path.join(dp, x)
            new[os.path.relpath(q, ch).replace(os.sep, "/")] = (q, os.path.getsize(q))
    tex = {r for r in new if r.endswith((".bntx", ".bntx.zs"))}
    parts = set(spans(h[7], h[8]))
    for r in tex:
        parts |= set(spans(data + ent[r][1], ent[r][2]))
    put, big = {}, []       # rel: (offset in the data, bytes to clear)
    for r, (q, n) in new.items():
        _f, off, size = ent[r]
        if n <= al(size) and set(spans(data + off, size)) <= parts:
            put[r] = (off, size)
        else:
            big.append(r)
    order = sorted((off, size, r) for r, (_f, off, size) in ent.items() if size)
    for r in big:           # into the room neighbouring textures left
        n = new[r][1]
        for i in range(len(order)):
            need, m, hit = 0, i, False
            while m < len(order) and m < i + 40 and order[m][2] in tex and put.get(order[m][2]) == order[m][:2] \
                    and set(spans(data + order[m][0], order[m][1])) <= parts:
                need += al(new[order[m][2]][1])
                m += 1
                end = order[m - 1][0] + order[m - 1][1]
                if order[i][0] + need + n <= end:
                    hit = True
                    break
            if hit:
                at = order[i][0]
                for _o, _s, rr in order[i:m]:
                    k = al(new[rr][1])
                    put[rr] = (at, k)
                    at += k
                put[r] = (at, end - at)
                break
        else:
            raise SystemExit("No encuentro sitio para %s" % r)
    for r, (off, _c) in put.items():
        struct.pack_into("<QQ", fm, ent[r][0] + 8, off, new[r][1])
    os.makedirs(out, exist_ok=True)
    F = {}
    for k in sorted(parts):
        shutil.copyfile(os.path.join(src, str(k)), os.path.join(out, str(k)))
        os.chmod(os.path.join(out, str(k)), 0o644)
        F[k] = open(os.path.join(out, str(k)), "r+b")

    def w(o, b):
        i = 0
        while i < len(b):
            k, at = divmod(o + i, P)
            n = min(len(b) - i, P - at)
            F[k].seek(at)
            F[k].write(b[i:i + n])
            i += n
    for r, (off, clear) in put.items():
        b = open(new[r][0], "rb").read()
        w(data + off, b + bytes(max(0, clear - len(b))))
    w(h[7], bytes(fm))
    for f in F.values():
        f.close()
    return sorted(parts), new


def check(src, out, parts, new, tmp):
    v = os.path.join(tmp, "vista")
    os.makedirs(v)
    for k in os.listdir(src):
        if k.isdigit():
            os.symlink(os.path.abspath(os.path.join(out if int(k) in parts else src, k)), os.path.join(v, k))
    a, b = rp.Parts(src), rp.Parts(v)
    fa, fb = rp.image_files(a), rp.image_files(b)
    assert fa.keys() == fb.keys(), "la lista de archivos cambió"
    s = sorted((o, n) for o, n in fb.values() if n)
    assert all(x[0] + x[1] <= y[0] for x, y in zip(s, s[1:])), "archivos encimados"
    for r, (o, n) in fb.items():
        if r in new:
            assert n == new[r][1] and b.read(o, n) == open(new[r][0], "rb").read(), r
        else:
            assert fa[r] == (o, n), r
            if set(spans(o, n)) & set(parts):
                for i in range(0, n, 1 << 24):
                    k = min(1 << 24, n - i)
                    assert a.read(o + i, k) == b.read(o + i, k), r
    return len(fb)


def main():
    a = sys.argv[1:]
    luz = "--sin-luz" not in a
    a = [x for x in a if x != "--sin-luz"]
    jobs = max(1, (os.cpu_count() or 2) - 2)
    if "-j" in a:
        i = a.index("-j")
        jobs = int(a[i + 1])
        del a[i:i + 2]
    if len(a) != 2 or not os.path.isfile(os.path.join(a[0], "0")):
        raise SystemExit(__doc__)
    src, out = a
    if os.path.exists(out) and os.listdir(out):
        raise SystemExit("La carpeta de salida no está vacía: %s" % out)
    img = rp.Parts(src)
    files = rp.image_files(img)
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(out))) as tmp:
        romfs, work = os.path.join(tmp, "romfs"), os.path.join(tmp, "work")
        print("1/4 Sacando las texturas...", flush=True)
        for r, (o, n) in files.items():
            if r.endswith((".bntx", ".bntx.zs", ".rsizetable.zs")) or r == "Pack/ZsDic.pack.zs" \
                    or r.endswith("/meta.bkprmb.zs"):
                assert ".." not in r.split("/") and not r.startswith("/"), r
                q = os.path.join(romfs, r)
                os.makedirs(os.path.dirname(q), exist_ok=True)
                with open(q, "wb") as f:
                    f.write(img.read(o, n))
        print("2/4 Recortando...", flush=True)
        if rp.cmd_textures(romfs, work, jobs):
            raise SystemExit("Hubo errores: no se escribió nada")
        if luz:
            lights(romfs, rp.changed_dir(work))
        if not any(f for _d, _s, f in os.walk(rp.changed_dir(work))):
            raise SystemExit("No hay nada que recortar: ya estaban recortadas")
        rp.cmd_rstb(romfs, work)
        print("3/4 Escribiendo...", flush=True)
        parts, new = write(img, src, rp.changed_dir(work), out)
        print("4/4 Comprobando...", flush=True)
        n = check(src, out, parts, new, tmp)
    print("LISTO: %d archivos comprobados. Copia a la consola solo las partes: %s" % (n, ", ".join(map(str, parts))))


if __name__ == "__main__":
    main()
