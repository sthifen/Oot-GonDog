#include "language.hpp"
// Shaders rápidos en la consola. Por cada shader de la receta: sacarlo del juego, traducirlo, aplicarle los
// cambios de texto y compilarlo. Lo hecho se va guardando, así que se puede parar y seguir otro día.
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef GD_PC
#include <thread>
#include "../pc/pc.hpp"
#endif
#include <zstd.h>

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef __SWITCH__
#include <switch.h>
#endif

#include "core.hpp"
#include "cable.hpp"
#include "modos.h"
#include "motor.h"
#include "rapidos.hpp"
#include "traductor.h"

extern "C" const uint8_t kReceta[];
extern "C" const uint32_t kRecetaSize;
extern "C" const uint8_t kListas[];
extern "C" const uint32_t kListasSize;

namespace rapidos {
namespace {
using core::Bytes;
#ifdef GD_PC
int hilos_pc(size_t cada) { // tantos como núcleos, si la memoria alcanza
    static const int n = std::max(1, (int)std::thread::hardware_concurrency() - 1);
    return std::clamp((int)(gdpc::free_ram() / cada), 1, std::min(n, 32));
}
#define kHilos hilos_pc(420u << 20)
#else
constexpr int kHilos = 3;
#endif
constexpr size_t kArena = 352u << 20, kTraductorMax = 96u << 20;
constexpr uint32_t kScratchSet = 0x80000000;
const std::string kHecho = std::string(core::kData) + "/rapidos-avance.bin";
const std::string kPropio = std::string(core::kData) + "/shaders-propios.pack";
const std::string kVisto = std::string(core::kData) + "/rapidos-vistos.txt"; // qué faltaba la última vez que se miró
const std::string kGuardado = std::string(core::kData) + "/shaders-de-gondog.pack"; // apartados mientras hay una versión vieja
const std::string kMios = std::string(core::kData) + "/shaders-mios"; // la persona volvió a los suyos: no se tocan hasta que lo pida
const std::string kSinPropio = std::string(core::kData) + "/shaders-propios.no"; // antes no había shaders.fix.pack

constexpr const char* kListo = "/shaders.fix.pack.listo";

#pragma pack(push, 1)
struct Fila {
    uint64_t key;
    uint32_t ctl, nctl, code, ncode, x0, x1, c0, c1;
    uint16_t file, maxreg;
    uint8_t stage, mode, sha[8];
    uint32_t job, prefix, delta;
    uint16_t tope; // vueltas máximas de los bucles que suman; 0: no se toca
};
struct Entrada { uint64_t key; uint32_t off, size; };
#pragma pack(pop)
static_assert(sizeof(Fila) == 68);

struct Receta {
    Bytes b;
    std::vector<std::pair<std::string, uint32_t>> files; // ruta y tamaño abierto
    const Fila* f = nullptr;
    // En orden: los n1 que más se usan, con los que ya se juega bien; los que se usan a veces, hasta n2; los demás del juego,
    // hasta n; y al final los que solo hacen falta sin shaders.pack.
    uint32_t n1 = 0, n2 = 0, n = 0;
    bool base = false; // está shaders.pack: el que falte se ve igual, solo pesa más
    std::vector<std::pair<const uint8_t*, uint32_t>> s{{nullptr, 0}};
    bool load(const std::string& game) {
        unsigned long long z = ZSTD_getFrameContentSize(kReceta, kRecetaSize);
        if (z < 24 || z > (64u << 20)) return false;
        b.resize(z);
        if (ZSTD_decompress(b.data(), z, kReceta, kRecetaSize) != z || memcmp(b.data(), "GDRAPID2", 8)) return false;
        const uint8_t* p = b.data() + 8;
        uint32_t h[6];
        memcpy(h, p, 24);
        p += 24;
        for (uint32_t i = 0; i < h[0]; i++) {
            uint32_t t; uint16_t l;
            memcpy(&t, p, 4); memcpy(&l, p + 4, 2);
            files.push_back({std::string((const char*)p + 6, l), t});
            p += 6 + l;
        }
        f = (const Fila*)p;
        struct stat st;
        base = !stat(((title::reading().empty() ? game : title::reading()) + "/shaders.pack").c_str(), &st) && st.st_size > (1 << 20);
        n1 = base ? h[3] : h[1]; // sin él, lo que falte no se dibuja: se hacen todos de una vez
        n2 = base ? std::max(h[5], h[3]) : h[1];
        n = base ? h[4] : h[1];
        p += (size_t)h[1] * sizeof(Fila);
        const uint8_t* d = p + 4 * h[2];
        for (uint32_t i = 0; i < h[2]; i++) {
            uint32_t l;
            memcpy(&l, p + 4 * i, 4);
            s.push_back({d, l});
            d += l;
        }
        return d == b.data() + z;
    }
};

// ───────── Archivos del juego: la imagen de la SD o la carpeta suelta ─────────
struct Juego {
    void* img = nullptr;
    std::string dir;
    std::map<std::string, std::pair<uint64_t, uint64_t>> at;
    ~Juego() { if (img) diet::image_close(img); }
    bool open(const std::string& game, const Receta& r) {
        img = diet::image_open(game);
        if (!img) {
            for (std::string d : {game + "/updates/" + std::to_string(core::kGameUpdate) + "/romfs", game + "/base/romfs", game + "/romfs"})
                if (core::exists(d + "/Pack/ZsDic.pack.zs")) { dir = d; return true; }
            return false;
        }
        uint64_t h[10];
        if (!diet::image_read(img, 0, h, sizeof(h)) || h[0] != 0x50) return false;
        if (h[4] > (64u << 20) || h[8] > (64u << 20)) return false;
        Bytes dt(h[4]), ft(h[8]);
        if (!diet::image_read(img, h[3], dt.data(), dt.size()) || !diet::image_read(img, h[7], ft.data(), ft.size())) return false;
        auto u = [](const Bytes& b, size_t o) { uint32_t v = 0; if (o + 4 <= b.size()) memcpy(&v, &b[o], 4); return v; };
        std::unordered_set<std::string> want{"/Pack/ZsDic.pack.zs"};
        for (auto& f : r.files) want.insert(f.first);
        for (size_t e = 0; e + 0x20 <= ft.size();) {
            uint32_t l = u(ft, e + 0x1c), up = u(ft, e);
            if (l > ft.size() - e - 0x20) return false;
            std::string p = "/" + std::string((const char*)&ft[e + 0x20], l);
            for (int k = 0; up && k < 32 && (size_t)up + 0x18 <= dt.size(); k++) {
                uint32_t m = std::min<size_t>(u(dt, up + 0x14), dt.size() - up - 0x18);
                p = "/" + std::string((const char*)&dt[up + 0x18], m) + p;
                up = u(dt, up);
            }
            if (want.count(p)) { uint64_t o, z; memcpy(&o, &ft[e + 8], 8); memcpy(&z, &ft[e + 16], 8); at[p] = {h[9] + o, z}; }
            e += 0x20 + ((l + 3) & ~3u);
        }
        return at.count("/Pack/ZsDic.pack.zs");
    }
};
struct Lector { // un archivo del juego, por trozos
    Juego& j;
    FILE* f = nullptr;
    uint64_t off = 0, left = 0;
    Lector(Juego& g, const std::string& p) : j(g) {
        if (j.img) { auto i = j.at.find(p); if (i != j.at.end()) { off = i->second.first; left = i->second.second; } }
        else if (cable::need(j.dir + p) && (f = fopen((j.dir + p).c_str(), "rb"))) { fseek(f, 0, SEEK_END); left = ftell(f); rewind(f); }
    }
    ~Lector() { if (f) fclose(f); }
    size_t get(uint8_t* b, size_t n) {
        n = std::min<uint64_t>(n, left);
        if (!n) return 0;
        if (f ? fread(b, 1, n, f) != n : !diet::image_read(j.img, off, b, n)) return 0;
        off += n; left -= n;
        return n;
    }
};
struct Dict { Bytes sarc; std::unordered_map<uint32_t, std::pair<const uint8_t*, size_t>> d; };
bool load_dicts(Juego& j, Dict& o) {
    Lector r(j, "/Pack/ZsDic.pack.zs");
    if (!r.left || r.left > (8u << 20)) return false;
    Bytes z(r.left);
    if (r.get(z.data(), z.size()) != z.size()) return false;
    unsigned long long n = ZSTD_getFrameContentSize(z.data(), z.size());
    if (n < 0x40 || n > (32u << 20)) return false;
    o.sarc.resize(n);
    if (ZSTD_decompress(o.sarc.data(), n, z.data(), z.size()) != n || memcmp(o.sarc.data(), "SARC", 4)) return false;
    auto u4 = [&](size_t p) { uint32_t v = 0; if (p + 4 <= n) memcpy(&v, &o.sarc[p], 4); return v; };
    uint32_t hs = u4(4) & 0xffff, st = u4(12), c = u4(hs + 4) >> 16;
    for (uint32_t i = 0; i < c; i++) {
        size_t a = (size_t)st + u4(hs + 12 + i * 16 + 8), b = (size_t)st + u4(hs + 12 + i * 16 + 12);
        if (a < b && b <= n && u4(a) == 0xEC30A437) o.d[u4(a + 4)] = {&o.sarc[a], b - a};
    }
    return true;
}

// ───────── Trabajo en curso ─────────
struct Pieza { const Fila* f; Bytes ctl, code; int left = 2; };
struct Obra {
    const Receta& r;
    std::atomic<uint64_t>&done;
    const std::atomic<bool>& stop;
    std::atomic<bool> fail{false};
    std::mutex mu;
    std::condition_variable hay, cabe;
    std::deque<std::unique_ptr<Pieza>> cola;
    bool fin = false;
    std::mutex wm;
    FILE* out = nullptr;
    std::vector<const Fila*> grandes; // no cupieron: se hacen al final, de a uno
    bool ultima = false;
    std::string err;
    std::atomic<uint32_t> made{0}, skipped{0};
    bool parar() const { return stop || fail; }
    void mal(const std::string& e) { std::lock_guard<std::mutex> l(mu); if (err.empty()) err = e; fail = true; hay.notify_all(); cabe.notify_all(); }
    bool pon(std::unique_ptr<Pieza> p) {
        std::unique_lock<std::mutex> l(mu);
        while (cola.size() >= 96 && !parar()) cabe.wait_for(l, std::chrono::milliseconds(300)); // la pausa no avisa
        if (parar()) return false;
        cola.push_back(std::move(p));
        hay.notify_one();
        return true;
    }
    std::unique_ptr<Pieza> saca() {
        std::unique_lock<std::mutex> l(mu);
        while (cola.empty() && !fin && !parar()) hay.wait_for(l, std::chrono::milliseconds(300));
        if (cola.empty() || parar()) return nullptr;
        auto p = std::move(cola.front());
        cola.pop_front();
        cabe.notify_one();
        return p;
    }
    // n = 0: este no se pudo hacer; queda el que ya tenía la persona.
    void guarda(const Fila& f, const uint8_t* d, uint32_t n) {
        uint32_t pre = n ? r.s[f.prefix].second : 0, t = pre + n;
        std::lock_guard<std::mutex> l(wm);
        if (fwrite(&f.key, 1, 8, out) != 8 || fwrite(&t, 1, 4, out) != 4 || (pre && fwrite(r.s[f.prefix].first, 1, pre, out) != pre) ||
            (n && fwrite(d, 1, n, out) != n)) { mal(tr_ui("No se pudo escribir en la SD. Revisa el espacio.", "Could not write to the SD card. Check the free space.")); return; }
        n ? made++ : skipped++;
        done++;
    }
};
// Lo mismo que tope() de pasos.py: los bucles que suman paran a las `vueltas` y no a 1048576.
bool pon_tope(uint8_t* d, size_t n, uint32_t vueltas) {
    size_t cas = 0, at = 0;
    for (int pasada = 0; pasada < 2; pasada++) {
        for (size_t i = 0; i + 8 <= n; i += 8) {
            if (i % 32 == 0) continue; // palabra de control
            uint64_t w;
            memcpy(&w, d + i, 8);
            const bool es = w >> 52 == 0x010 && (w >> 20 & 0xFFFFFFFF) == 1u << 20;
            if (!pasada) { cas += w >> 52 == 0xEEF; at += es; }
            else if (es) { w = (w & ~(0xFFFFFFFFull << 20)) | (uint64_t)vueltas << 20; memcpy(d + i, &w, 8); }
        }
        if (!at || at != cas) return false;
    }
    return true;
}
// Una cuenta sin resultado (NaN) sale con signo en el procesador de una PC y sin signo en el de la consola. Da igual
// al dibujar, pero cambia la huella: se escribe como en la PC. Devuelve cuántos cambió.
int nan_como_pc(uint8_t* d, size_t n) {
    int c = 0;
    for (size_t i = 0; i + 8 <= n; i += 8) {
        if (i % 32 == 0) continue; // palabra de control
        uint64_t w;
        memcpy(&w, d + i, 8);
        if (w >> 52 != 0x385 || (w >> 20 & 0x7ffff) != 0x7fc00) continue;
        w |= 1ull << 56;
        memcpy(d + i, &w, 8);
        c++;
    }
    return c;
}
struct Obrero {
    Obra& o;
    int id;
    std::unique_ptr<Pieza> p;
    std::string txt;
    bool parche(const Fila& f, const uint8_t* g, size_t n) {
        auto [d, m] = o.r.s[f.delta];
        if (!m) { txt.assign((const char*)g, n); return true; }
        txt.clear();
        size_t i = 0, s = 0;
        auto num = [&] { size_t v = 0; int h = 0; while (i < m) { uint8_t c = d[i++]; v |= (size_t)(c & 127) << h; h += 7; if (c < 128) break; } return v; };
        while (i < m) {
            size_t k = num(), l = k >> 1;
            if (k & 1) { if (l > m - i) return false; txt.append((const char*)d + i, l); i += l; }
            else {
                size_t q = num();
                s += q & 1 ? -((q + 1) >> 1) : q >> 1;
                if (s > n || l > n - s) return false;
                txt.append((const char*)g + s, l);
                s += l;
            }
        }
        return true;
    }
    void compila(const Fila& f, const uint8_t* g, size_t n) {
        unsigned char* d = nullptr;
        int k = 0;
        if (f.mode < sizeof(M) / sizeof(*M) && parche(f, g, n)) {
            const Modo& m = M[f.mode];
            const char* env[16] = {};
            char reg[8];
            int e = 0;
            for (; m.env[e]; e++) env[e] = m.env[e];
            if (f.maxreg) { snprintf(reg, sizeof(reg), "%u", f.maxreg); env[e++] = "O2N_UAM_MAXREG"; env[e++] = reg; }
            k = motor_compila(id, m.lib, f.stage, m.opt, env, txt.c_str(), &d);
            if (o.ultima) { char t[64]; snprintf(t, sizeof(t), "grande %016llx: %u MB%s", (unsigned long long)f.key, (unsigned)(motor_pico(id) >> 20), k > 0 ? "" : " NO SALIO"); core::trace(t); }
        }
        if (k <= 0 && !o.ultima && motor_falto(id)) {
            std::lock_guard<std::mutex> l(o.wm);
            o.grandes.push_back(&f);
            return;
        }
        uint8_t h[32];
        static const uint8_t zero[8] = {};
        if (k > 0 && f.tope && !pon_tope(d, k, f.tope)) k = 0;
        if (k > 0) title::sha256(d, k, h);
        if (k > 0 && memcmp(f.sha, zero, 8) && memcmp(f.sha, h, 8)) {
            if (nan_como_pc(d, k)) title::sha256(d, k, h);
            if (memcmp(f.sha, h, 8)) k = 0; // no salió como el probado: no se usa
        }
        o.guarda(f, d, k > 0 ? k : 0);
    }
    int pide(void* t, unsigned char* b, int cap) {
        if (traductor_memoria(t) > kTraductorMax) return 0; // se vacía y se sigue con otro
        while ((p = o.saca())) {
            const Fila& f = *p->f;
            if (f.file == 0xffff) { compila(f, nullptr, 0); continue; }
            auto [j, nj] = o.r.s[f.job];
            uint32_t h[3] = {nj, f.x1 - f.x0, f.c1 - f.c0};
            if (f.x1 < f.x0 || f.c1 < f.c0 || f.x1 > f.ncode || f.c1 > f.ncode || 12ull + h[0] + h[1] + h[2] > (uint64_t)cap) { o.guarda(f, nullptr, 0); continue; }
            memcpy(b, h, 12); memcpy(b + 12, j, nj); memcpy(b + 12 + nj, p->code.data() + f.x0, h[1]); memcpy(b + 12 + nj + h[1], p->code.data() + f.c0, h[2]);
            return 12 + h[0] + h[1] + h[2];
        }
        return 0;
    }
    void corre() {
        TraductorCb cb;
        cb.siguiente = [](void* s, void* t, unsigned char* b, int c) { return ((Obrero*)s)->pide(t, b, c); };
        cb.listo = [](void* s, const unsigned char* g, int n, const unsigned char*, int m) {
            Obrero* w = (Obrero*)s;
            const Fila& f = *w->p->f;
            if (m) w->o.guarda(f, nullptr, 0);
            else w->compila(f, g, n);
            w->p.reset();
        };
        while (!o.parar()) {
            int rc = traductor_corre(&cb, this);
            if (p) { o.guarda(*p->f, nullptr, 0); p.reset(); } // falló con este en la mano
            if (rc == -1) { o.mal(tr_ui("No alcanza la memoria.", "There is not enough memory.")); break; }
            std::lock_guard<std::mutex> l(o.mu);
            if (o.fin && o.cola.empty()) break;
        }
    }
};

struct Hilo {
#ifdef __SWITCH__
    Thread t{};
#else
    pthread_t t{};
#endif
    bool on = false;
    static void* go(void* w) { ((Obrero*)w)->corre(); return nullptr; }
    bool start(Obrero* w) {
#ifdef __SWITCH__
        if (R_FAILED(threadCreate(&t, [](void* a) { go(a); }, w, nullptr, 32u << 20, 0x3b, w->id))) return false;
        if (R_FAILED(threadStart(&t))) { threadClose(&t); return false; }
        on = true;
#else
        pthread_attr_t a;
        pthread_attr_init(&a);
        pthread_attr_setstacksize(&a, 32u << 20);
        on = !pthread_create(&t, &a, go, w);
#endif
        return on;
    }
    void join() {
        if (!on) return;
#ifdef __SWITCH__
        threadWaitForExit(&t);
        threadClose(&t);
#else
        pthread_join(t, nullptr);
#endif
        on = false;
    }
};

bool key_ok(const Pieza& p) {
    Bytes b(p.ctl.begin(), p.ctl.begin() + 0x48);
    memset(&b[0x30], 0, 4);
    b.insert(b.end(), p.code.begin(), p.code.end());
    uint8_t h[32];
    title::sha256(b.data(), b.size(), h);
    uint64_t k = 0;
    for (int i = 0; i < 8; i++) k = k << 8 | h[i];
    return k == p.f->key;
}

// Abre un archivo del juego por partes y reparte sus shaders. false: hay que parar.
bool reparte(Obra& o, Juego& j, const Dict& dic, const std::string& path, std::vector<const Fila*> fs) {
    struct Tramo { uint64_t a, z; Pieza* p; Bytes* b; };
    std::unordered_map<Pieza*, std::unique_ptr<Pieza>> viva;
    std::vector<Tramo> t;
    for (auto f : fs) {
        if (f->nctl < 0x48 || f->nctl > 0x10000 || !f->ncode || f->ncode > (4u << 20)) { o.guarda(*f, nullptr, 0); continue; }
        auto p = std::make_unique<Pieza>();
        p->f = f;
        t.push_back({f->ctl, (uint64_t)f->ctl + f->nctl, p.get(), &p->ctl});
        t.push_back({f->code, (uint64_t)f->code + f->ncode, p.get(), &p->code});
        viva[p.get()] = std::move(p);
    }
    std::sort(t.begin(), t.end(), [](const Tramo& a, const Tramo& b) { return a.a < b.a; });
    Lector in(j, path);
    ZSTD_DCtx* dc = ZSTD_createDCtx();
    Bytes ib(1u << 20), ob(1u << 20);
    std::vector<Tramo> act;
    size_t nx = 0;
    uint64_t pos = 0;
    bool first = true, ok = dc != nullptr, plain = false;
    auto trozo = [&](const uint8_t* d, size_t n) {
        while (nx < t.size() && t[nx].a < pos + n) act.push_back(t[nx++]);
        for (size_t i = 0; i < act.size();) {
            Tramo& a = act[i];
            uint64_t x = std::max(a.a, pos), y = std::min(a.z, pos + n);
            a.b->insert(a.b->end(), d + (x - pos), d + (y - pos));
            if (y < a.z) { i++; continue; }
            Pieza* p = a.p;
            act[i] = act.back();
            act.pop_back();
            if (--p->left) continue;
            auto own = std::move(viva[p]);
            viva.erase(p);
            if (!key_ok(*own)) o.guarda(*own->f, nullptr, 0);
            else if (!o.pon(std::move(own))) return false;
        }
        pos += n;
        return !o.parar();
    };
    while (ok && (nx < t.size() || !act.empty())) {
        size_t n = in.get(ib.data(), ib.size());
        if (!n) break;
        if (first) {
            first = false;
            plain = n < 4 || memcmp(ib.data(), "\x28\xb5\x2f\xfd", 4);
            if (!plain)
                if (uint32_t id = ZSTD_getDictID_fromFrame(ib.data(), n)) {
                    auto i = dic.d.find(id);
                    if (i == dic.d.end() || ZSTD_isError(ZSTD_DCtx_loadDictionary(dc, i->second.first, i->second.second))) break;
                }
            ZSTD_DCtx_setParameter(dc, ZSTD_d_windowLogMax, 27);
        }
        if (plain) { ok = trozo(ib.data(), n); continue; }
        ZSTD_inBuffer zi{ib.data(), n, 0};
        while (ok && zi.pos < zi.size) {
            ZSTD_outBuffer zo{ob.data(), ob.size(), 0};
            if (ZSTD_isError(ZSTD_decompressStream(dc, &zo, &zi))) { in.left = 0; break; }
            ok = trozo(ob.data(), zo.pos);
        }
        // lo que quede dentro del descompresor
        while (ok) {
            ZSTD_outBuffer zo{ob.data(), ob.size(), 0};
            if (ZSTD_isError(ZSTD_decompressStream(dc, &zo, &zi)) || !zo.pos) break;
            ok = trozo(ob.data(), zo.pos);
        }
    }
    ZSTD_freeDCtx(dc);
    if (ok) for (auto& v : viva) o.guarda(*v.second->f, nullptr, 0); // no estaban donde se esperaba
    return ok && !o.parar();
}

// ───────── Avance y paquete final ─────────
const char* const kMotor = "-2"; // cambia cuando el motor puede hacer alguno que antes no salía: se intenta otra vez
uint64_t size_of(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) ? 0 : st.st_size;
}
std::string receta_id() { return core::sha_hex(kReceta, kRecetaSize).substr(0, 16); }
struct Hecho { uint64_t off; uint32_t size; };
// Lee el avance; si la última anotación quedó cortada, se ignora desde ahí. fin: hasta dónde vale.
bool read_progress(std::unordered_map<uint64_t, Hecho>& m, uint64_t& fin) {
    FILE* f = fopen(kHecho.c_str(), "rb");
    if (!f) return false;
    char id[16];
    bool ok = fread(id, 1, 16, f) == 16 && receta_id() == std::string(id, 16);
    fseek(f, 0, SEEK_END);
    uint64_t z = ftell(f), p = 16;
    while (ok && p + 12 <= z) {
        uint64_t k; uint32_t n;
        if (fseek(f, p, SEEK_SET) || fread(&k, 1, 8, f) != 8 || fread(&n, 1, 4, f) != 4 || n > z - p - 12) break;
        m[k] = {p + 12, n};
        p += 12 + n;
    }
    fclose(f);
    fin = p;
    return ok;
}
bool read_index(FILE* f, std::vector<Entrada>& v, uint32_t& scratch) {
    char h[16];
    uint32_t n;
    if (fread(h, 1, 16, f) != 16 || memcmp(h, "O2NSHPK1", 8)) return false;
    memcpy(&n, h + 8, 4);
    memcpy(&scratch, h + 12, 4);
    if (n > 200000) return false;
    v.resize(n);
    return !n || fread(v.data(), sizeof(Entrada), n, f) == n;
}
uint32_t dksh_at(const uint8_t* b, size_t n) { // cabecera del pack antes del módulo
    if (n < 8) return n;
    size_t p = 8 + 2 * ((size_t)b[1] + b[2] + b[3] + b[4]) + 6 * (size_t)b[6];
    return std::min(n, (p + 7) & ~(size_t)7);
}
bool igual(const Receta& r, const Fila& f, const Bytes& b) { // ¿este trozo del pack es el que pide la receta?
    auto [pre, a] = r.s[f.prefix];
    uint8_t h[32];
    if (b.size() <= a || memcmp(b.data(), pre, a)) return false;
    title::sha256(b.data() + a, b.size() - a, h);
    return !memcmp(h, f.sha, 8);
}
// Compara uno por uno el shaders.fix.pack de ahora con la receta.
// nuestros: lo que hay lo hizo la receta de una versión anterior de GonDog (o su comando de PC). No es de la persona: se actualiza.
struct Mirada { uint32_t faltan = 0, distintos = 0, resto = 0, propios = 0, mueven = 0, mueven_no = 0; bool nuestros = false; std::unordered_set<uint64_t> bien; }; // resto: los que van después; propios: de los n1, cuántos están; mueven: de los n1, los que ponen cada cosa en su lugar y no son los de la receta; mueven_no: y no hay ninguno
constexpr struct { uint64_t key, sha; } kAnteriores[] = {
#include "anteriores.inc"
};
bool de_antes(uint64_t key, const Bytes& b) {
    for (auto& a : kAnteriores) {
        if (a.key != key) continue;
        const uint32_t d = dksh_at(b.data(), b.size());
        uint8_t h[32];
        title::sha256(b.data() + d, b.size() - d, h);
        return !memcmp(h, &a.sha, 8);
    }
    return false;
}
std::string pack_id(const std::string& pack) { // de su índice: cambia si cambia cualquier tamaño o lugar
    std::vector<Entrada> v;
    uint32_t sc = 0;
    cable::need(pack, 0, 16 + 200000 * sizeof(Entrada));
    FILE* f = fopen(pack.c_str(), "rb");
    bool ok = f && read_index(f, v, sc);
    if (f) { fseek(f, 0, SEEK_END); sc = ftell(f); fclose(f); }
    return ok ? core::sha_hex(v.data(), v.size() * sizeof(Entrada)).substr(0, 24) + "-" + std::to_string(sc) : "nada";
}
Mirada mira(const Receta& r, const std::string& pack) {
    Mirada m;
    std::vector<Entrada> v;
    uint32_t sc;
    cable::need(pack);
    FILE* f = fopen(pack.c_str(), "rb");
    if (f && !read_index(f, v, sc)) v.clear();
    std::unordered_map<uint64_t, const Fila*> q;
    for (uint32_t i = 0; i < r.n; i++) q[r.f[i].key] = &r.f[i];
    const Fila* fin = r.f + r.n1;
    std::sort(v.begin(), v.end(), [](const Entrada& a, const Entrada& b) { return a.off < b.off; }); // la SD lee mejor seguido
    if (f) setvbuf(f, nullptr, _IOFBF, 1u << 20);
    Bytes b;
    size_t antes = 0;
    for (const Fila* x = r.f; x < fin; x++) m.mueven += x->stage != 1;
    m.mueven_no = m.mueven;
    for (auto& e : v) {
        auto i = q.find(e.key);
        if (i == q.end() || e.size > (8u << 20)) continue;
        b.resize(e.size);
        if (fseek(f, e.off, SEEK_SET) || fread(b.data(), 1, b.size(), f) != b.size()) continue;
        const bool mueve = i->second < fin && i->second->stage != 1;
        m.mueven_no -= mueve;
        if (igual(r, *i->second, b)) { m.bien.insert(e.key); m.propios += i->second < fin; m.mueven -= mueve; }
        else { m.distintos += i->second < fin; antes += de_antes(e.key, b); }
    }
    if (f) fclose(f);
    m.nuestros = antes * 10 >= std::size(kAnteriores) * 9;
    m.faltan = r.n1 - m.propios - m.distintos;
    m.resto = r.n - r.n1 - (m.bien.size() - m.propios);
    return m;
}
// Casi todos los que más se usan están, aunque sean de otra versión: con esos ya se juega. De ellos solo se exigen los que mueven cosas
// (los de versiones viejas hacen temblar hojas, lianas y telas, y mezclados parpadean); los de color se ofrecen.
bool probar() { return core::exists(std::string(core::kData) + "/probar-rapidos"); } // para probar el botón en una consola que ya los tiene: se crea a mano
bool sirven(const Receta& r, uint32_t faltan, uint32_t distintos, uint32_t mueven_no) {
    const uint32_t color = std::count_if(r.f, r.f + r.n1, [](const Fila& f) { return f.stage == 1; });
    return r.base && faltan + distintos && (faltan - std::min(faltan, mueven_no)) < color / 4 && !probar();
}
// Un avance de antes de actualizar GonDog: se queda lo que la receta de ahora pide igual.
void rescata(const Receta& r) {
    cable::need(kHecho);
    FILE* f = fopen(kHecho.c_str(), "rb");
    if (!f) return;
    const std::string tmp = kHecho + ".tmp";
    char id[16];
    bool ok = fread(id, 1, 16, f) == 16;
    if (!ok || receta_id() == std::string(id, 16)) { fclose(f); return; }
    std::unordered_map<uint64_t, const Fila*> q;
    for (uint32_t i = 0; i < r.n; i++) q[r.f[i].key] = &r.f[i];
    FILE* o = fopen(tmp.c_str(), "wb");
    ok = o && fwrite(receta_id().data(), 1, 16, o) == 16;
    Bytes b;
    uint64_t k;
    uint32_t n;
    while (ok && fread(&k, 1, 8, f) == 8 && fread(&n, 1, 4, f) == 4 && n <= (8u << 20)) {
        b.resize(n);
        if (n && fread(b.data(), 1, n, f) != n) break;
        auto i = q.find(k);
        if (n && i != q.end() && igual(r, *i->second, b)) ok = fwrite(&k, 1, 8, o) == 8 && fwrite(&n, 1, 4, o) == 4 && fwrite(b.data(), 1, n, o) == n;
    }
    fclose(f);
    if (o) ok = !fclose(o) && ok;
    if (ok) { unlink(kHecho.c_str()); cable::mueve(tmp.c_str(), kHecho.c_str()); }
    else unlink(tmp.c_str());
}
std::string anota_id(const Receta& r) { return receta_id() + kMotor + "/" + std::to_string(r.n1); } // con o sin shaders.pack no se pide lo mismo
void anota(const Receta& r, const std::string& pack, uint32_t faltan, uint32_t distintos, uint32_t fallaron, bool nuestros, uint32_t resto, uint32_t mueven, uint32_t mueven_no) {
    std::string t = anota_id(r) + " " + pack_id(pack) + " " + std::to_string(faltan) + " " + std::to_string(distintos) + " " + std::to_string(fallaron) + (nuestros ? " 1 " : " 0 ") + std::to_string(resto) + " " + std::to_string(mueven) + " " + std::to_string(mueven_no);
    core::write_file(kVisto, Bytes(t.begin(), t.end()));
}
bool copy(FILE* in, uint64_t off, uint32_t n, FILE* out, Bytes& b) {
    b.resize(n);
    return !fseek(in, off, SEEK_SET) && fread(b.data(), 1, n, in) == n && fwrite(b.data(), 1, n, out) == n;
}
bool assemble(const std::string& game, const std::unordered_map<uint64_t, Hecho>& hecho, bool ajenos, uint32_t& made, std::string& err) {
    const std::string fix = game + "/shaders.fix.pack", tmp = game + "/shaders.fix.pack.tmp";
    struct It { Entrada e; bool nuevo; uint64_t off; };
    std::vector<It> all;
    std::vector<Entrada> v;
    uint32_t scratch = 0;
    FILE* a = fopen(kHecho.c_str(), "rb");
    cable::need(fix);
    FILE* b = fopen(fix.c_str(), "rb");
    if (b && !read_index(b, v, scratch)) { fclose(b); b = nullptr; v.clear(); scratch = 0; } // de otro formato: se guarda aparte
    for (auto& [k, h] : hecho) if (h.size) all.push_back({{k, 0, h.size}, true, h.off});
    made = all.size();
    for (auto& e : v) { auto i = hecho.find(e.key); if (i == hecho.end() || !i->second.size) all.push_back({e, false, e.off}); }
    std::sort(all.begin(), all.end(), [](const It& x, const It& y) { return x.e.key < y.e.key; });
    uint64_t off = 16 + sizeof(Entrada) * all.size();
    for (auto& x : all) { off = (off + 7) & ~7ull; x.e.off = off; off += x.e.size; }
    FILE* o = a && off < (4ull << 30) ? fopen(tmp.c_str(), "wb") : nullptr;
    bool ok = o != nullptr;
    uint32_t need = 0;
    if (ok) {
        setvbuf(o, nullptr, _IOFBF, 4u << 20);
        uint32_t h[2] = {(uint32_t)all.size(), 0};
        ok = fwrite("O2NSHPK1", 1, 8, o) == 8 && fwrite(h, 1, 8, o) == 8;
        for (auto& x : all) ok = ok && fwrite(&x.e, 1, sizeof(Entrada), o) == sizeof(Entrada);
        uint64_t at = 16 + sizeof(Entrada) * all.size();
        Bytes buf;
        for (auto& x : all) {
            static const char z[8] = {};
            ok = ok && fwrite(z, 1, x.e.off - at, o) == x.e.off - at && copy(x.nuevo ? a : b, x.off, x.e.size, o, buf);
            if (!ok) break;
            at = x.e.off + x.e.size;
            uint32_t d = dksh_at(buf.data(), buf.size()), po = 0, s = 0;
            if (buf[0] != 5 && d + 24 <= buf.size()) { // los de cómputo no cuentan
                memcpy(&po, &buf[d + 16], 4);
                if ((uint64_t)d + po + 24 <= buf.size()) memcpy(&s, &buf[d + po + 20], 4);
                need = std::max(need, s);
            }
        }
        uint32_t w = kScratchSet | need;
        ok = ok && !fseek(o, 12, SEEK_SET) && fwrite(&w, 1, 4, o) == 4;
        ok = !fclose(o) && ok;
    }
    if (a) fclose(a);
    if (b) fclose(b);
    if (!ok) { unlink(tmp.c_str()); err = tr_ui("No se pudo armar el archivo final. Revisa el espacio de la SD.", "Could not build the final file. Check the free space on the SD card."); return false; }
    // Desde aquí el nuevo está entero: si se apaga, check() termina el cambio.
    const std::string listo = game + kListo;
    unlink(listo.c_str());
    ok = !cable::mueve(tmp.c_str(), listo.c_str());
    // Los de la persona se guardan solo la primera vez: así «volver» siempre da los suyos.
    if (ok && ajenos && !core::exists(kPropio) && !core::exists(kSinPropio)) {
        if (core::exists(fix)) ok = !cable::mueve(fix.c_str(), kPropio.c_str());
        else ok = core::write_file(kSinPropio, Bytes{'1'});
    }
    if (ok) { unlink(fix.c_str()); ok = !cable::mueve(listo.c_str(), fix.c_str()); }
    if (!ok) {
        if (!core::exists(fix) && core::exists(kPropio)) cable::mueve(kPropio.c_str(), fix.c_str());
        unlink(tmp.c_str());
        unlink(listo.c_str());
        err = tr_ui("No se pudo cambiar el archivo de shaders. Quedaron los de antes.", "Could not replace the shader file. Your previous shaders were kept.");
    }
    return ok;
}
// Del avance queda solo esto: lo demás ya está en shaders.fix.pack.
void deja(const std::unordered_map<uint64_t, Hecho>& m) {
    const std::string tmp = kHecho + ".tmp";
    FILE *a = m.empty() ? nullptr : fopen(kHecho.c_str(), "rb"), *o = a ? fopen(tmp.c_str(), "wb") : nullptr;
    bool ok = o && fwrite(receta_id().data(), 1, 16, o) == 16;
    Bytes b;
    if (ok) for (auto& [k, h] : m) ok = ok && fwrite(&k, 1, 8, o) == 8 && fwrite(&h.size, 1, 4, o) == 4 && (!h.size || copy(a, h.off, h.size, o, b));
    if (a) fclose(a);
    if (o) ok = !fclose(o) && ok;
    unlink(kHecho.c_str());
    if (ok) cable::mueve(tmp.c_str(), kHecho.c_str());
    else unlink(tmp.c_str());
}
uint64_t free_memory() {
#ifdef __SWITCH__
    u64 t = 0, u = 0;
    svcGetInfo(&t, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
    svcGetInfo(&u, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
    return t; // en homebrew el montón ya cuenta como usado: vale el total
#else
    return getenv("GONDOG_POCA") ? 400u << 20 : 4000u << 20;
#endif
}
} // namespace

// Los que trae por dentro un NSP único: el programa nuevo no los toma de ahí, pero sirven igual.
static std::string dentro(const std::string& game) {
    const std::string x = title::reading().empty() || game.empty() || core::exists(game + "/shaders.fix.pack") ? "" : title::extra_root();
    return !x.empty() && size_of(x + "/shaders.fix.pack") > (16u << 20) ? x + "/shaders.fix.pack" : "";
}
uint64_t packed(const std::string& game) { const std::string d = dentro(game); return d.empty() ? 0 : size_of(d); }
bool unpack(const std::string& game, std::atomic<uint64_t>& done, const std::atomic<bool>& stop) {
    const std::string d = dentro(game), to = game + "/shaders.fix.pack", tmp = to + ".tmp";
    if (d.empty()) return true;
    FILE *a = fopen(d.c_str(), "rb"), *b = fopen(tmp.c_str(), "wb");
    Bytes z(4u << 20);
    bool ok = a && b;
    uint64_t n = 0;
    for (size_t k; ok && !stop && (k = fread(z.data(), 1, z.size(), a)); n += k, done += k) ok = fwrite(z.data(), 1, k, b) == k;
    if (a) fclose(a);
    if (b) ok = !fclose(b) && ok;
    ok = ok && !stop && n == size_of(d) && !rename(tmp.c_str(), to.c_str());
    if (!ok) unlink(tmp.c_str());
    else if (!core::exists(kPropio) && !core::exists(kSinPropio)) { core::make_dirs(core::kData); core::write_file(kSinPropio, Bytes{'1'}); } // siguen en el NSP: no hace falta guardarlos aparte
    return ok || stop;
}

Info check(const std::string& game) {
    Info i;
    if (game.empty()) { i.state = NoGame; return i; }
    const std::string d = dentro(game);
    i.inside = !d.empty();
    Receta r;
    if (!r.load(game)) return i;
    const std::string fix = i.inside ? d : game + "/shaders.fix.pack", listo = game + kListo;
    // Se apagó en medio del cambio.
    if (i.inside) {}
    else if (core::exists(listo)) { unlink(fix.c_str()); cable::mueve(listo.c_str(), fix.c_str()); }
    else if (!core::exists(fix) && core::exists(kPropio)) cable::mueve(kPropio.c_str(), fix.c_str());
    i.own = core::exists(kPropio); // quien no tenía ninguno no tiene a cuáles volver: sería borrar horas de trabajo
    // Mirarlos es leer hasta 600 MB: se hace una vez y se anota mientras el archivo y la receta sean los mismos.
    core::Bytes b;
    char id[48] = "", pk[64] = "";
    uint32_t falta = 0, dist = 0, mal = 0, nuestros = 0, resto = 0, mueven = 0, mueven_no = 0;
    bool sabido = core::read_file(kVisto, b);
    b.push_back(0);
    sabido = sabido && sscanf((const char*)b.data(), "%47s %63s %u %u %u %u %u %u %u", id, pk, &falta, &dist, &mal, &nuestros, &resto, &mueven, &mueven_no) == 9 && anota_id(r) == id && pack_id(fix) == pk;
    if (!sabido) {
        core::trace("comparar shaders");
        Mirada m = mira(r, fix);
        falta = m.faltan;
        dist = m.distintos;
        nuestros = m.nuestros;
        resto = m.resto;
        mueven = m.mueven;
        mueven_no = m.mueven_no;
        mal = 0;
        core::make_dirs(core::kData);
        anota(r, fix, falta, dist, 0, nuestros, resto, mueven, mueven_no);
    }
    i.total = r.n1;
    i.need = falta + dist;
    i.failed = mal;
    if (i.need && core::exists(kMios)) { i.state = Other; return i; }
    i.rest = resto;
    const bool solo = sirven(r, falta, dist, mueven_no);
    if (solo) { i.total = i.need; i.rest += i.need - mueven; i.need = mueven; }
    if (!i.need && !i.rest) { i.state = Done; return i; }
    if (core::game_copy(game).state != core::GameCopy::Good) { i.state = i.need ? NoGame : Done; i.rest = 0; return i; }
    i.low = free_memory() < (1700u << 20);
    std::unordered_map<uint64_t, Hecho> m;
    uint64_t fin;
    uint32_t a = 0, z = 0; // ya hechos de cada parte
    if (read_progress(m, fin)) for (uint32_t k = 0; k < r.n; k++) if (m.count(r.f[k].key)) (k < r.n1 && !(solo && r.f[k].stage == 1) ? a : z)++;
    i.state = !i.need ? Done : i.low ? LowMemory : a ? Halfway : Ready;
    i.need -= std::min(i.need, a);
    if (i.rest) i.rest -= std::min(i.rest - 1, z); // hechos todos pero sin armar: queda uno por contar
    return i;
}

Result run(const std::string& game, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop, bool rest) {
    Result res;
    if (title::running() == title::Game) { res.err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return res; }
    Receta r;
    if (!r.load(game)) { res.err = tr_ui("La receta de shaders está dañada. Actualiza GonDog.", "The shader recipe is damaged. Update GonDog."); return res; }
    const std::string fix = game + "/shaders.fix.pack";
    core::make_dirs(core::kData);
    Mirada tiene = mira(r, fix);
    const bool solo = !rest && sirven(r, tiene.faltan, tiene.distintos, tiene.mueven_no);
    auto toca = [&](const Fila& f) { return !solo || f.stage != 1; };
    if (probar()) tiene = {}; // hacerlos todos
    unlink(kMios.c_str());
    const uint32_t hasta = rest ? r.n : r.n1;
    uint32_t pide = 0;
    for (uint32_t i = 0; i < hasta; i++) pide += toca(r.f[i]) && !tiene.bien.count(r.f[i].key);
    total = pide;
    const uint64_t cabe_mb = (pide * 34000ull >> 20) + (size_of(fix) >> 20) + 250; // el avance y el archivo final, antes de borrar el de ahora
    struct statvfs sv;
    if (!statvfs(game.c_str(), &sv) && (uint64_t)sv.f_bavail * sv.f_frsize < cabe_mb << 20)
        { res.err = tr_ui("Falta espacio en la SD: libera ", "Not enough space on the SD card. Free up ") + std::to_string(cabe_mb) + " MB."; return res; }
    std::unordered_map<uint64_t, Hecho> hecho;
    uint64_t fin = 16;
    rescata(r);
    bool sigue = read_progress(hecho, fin);
    if (sigue) { if (truncate(kHecho.c_str(), fin)) { sigue = false; hecho.clear(); } }
    FILE* out = fopen(kHecho.c_str(), sigue ? "ab" : "wb");
    if (!out) { res.err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card."); return res; }
    setvbuf(out, nullptr, _IOFBF, 1u << 20);
    if (!sigue) { hecho.clear(); fwrite(receta_id().data(), 1, 16, out); }
    uint32_t van = 0;
    for (uint32_t i = 0; i < hasta; i++) van += toca(r.f[i]) && hecho.count(r.f[i].key);
    done = van;
    Juego j;
    Dict dic;
    if (!j.open(game, r) || !load_dicts(j, dic)) { fclose(out); res.err = tr_ui("No encuentro los archivos del juego en la SD.", "GonDog couldn’t find the game files on the SD card."); return res; }
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    static bool listo = false;
    if (!listo) {
        traductor_prepara();
        listo = true;
    }
    Obra o{r, done, stop};
    o.out = out;
    // Una vuelta con hilos hilos sobre los que faltan.
    auto vuelta = [&](int hilos, auto&& falta) {
        std::vector<std::unique_ptr<Obrero>> w;
        std::vector<Hilo> h(hilos);
        int vivos = 0;
        o.fin = false;
        for (int i = 0; i < hilos; i++) { w.push_back(std::make_unique<Obrero>(Obrero{o, i, nullptr, {}})); vivos += h[i].start(w[i].get()); }
        if (!vivos) o.mal(tr_ui("No se pudo empezar: falta memoria.", "Could not start: not enough memory."));
        for (uint32_t i = 0; i < hasta && !o.parar();) {
            uint16_t file = r.f[i].file;
            std::vector<const Fila*> fs;
            for (const bool uno = i < r.n1; i < hasta && r.f[i].file == file && (i < r.n1) == uno; i++) if (toca(r.f[i]) && falta(&r.f[i])) fs.push_back(&r.f[i]);
            if (fs.empty()) continue;
            if (file == 0xffff) {
                for (auto f : fs) { auto p = std::make_unique<Pieza>(); p->f = f; if (!o.pon(std::move(p))) break; }
            } else reparte(o, j, dic, r.files[file].first, fs);
        }
        { std::lock_guard<std::mutex> l(o.mu); o.fin = true; }
        o.hay.notify_all();
        for (auto& x : h) x.join();
    };
    // Los más grandes piden hasta 2 GB: van primero, con la memoria todavía entera. Al final ya no cabían.
    static const std::unordered_set<uint64_t> kGrandes{0xe30678db92cf66ff, 0xaec4dfce7ab3cefa, 0xf0c1f33f84b619dc, 0xe4b49569547e3d47, 0x976d6a27ba1e8925, 0xe9db800a4acc9aec};
    auto grande = [&](const Fila* f) { return kGrandes.count(f->key) && !hecho.count(f->key) && !tiene.bien.count(f->key); };
    bool primero = false;
#ifdef GD_PC
    const int juntos = std::min(6, hilos_pc(2200u << 20));
#else
    const int juntos = 1;
#endif
    if (std::any_of(r.f, r.f + hasta, [&](const Fila& f) { return toca(f) && grande(&f); }))
        for (size_t mb : {2200, 2100, 2040, 2000, 1970, 1800, 1650}) if ((primero = motor_inicia(juntos, mb << 20))) { core::trace(("shaders grandes: " + std::to_string(mb) + " MB de " + std::to_string(free_memory() >> 20)).c_str()); break; }
    if (primero) {
        o.ultima = true;
        vuelta(juntos, grande);
        o.ultima = false;
        motor_cierra();
    }
    if (o.parar()) {}
    else if (const int hilos = kHilos; !motor_inicia(hilos, kArena)) o.mal(tr_ui("No alcanza la memoria. Abre GonDog con toda la memoria.", "There is not enough memory. Open GonDog with full memory access."));
    else vuelta(hilos, [&](const Fila* f) { return !hecho.count(f->key) && !tiene.bien.count(f->key) && !(primero && kGrandes.count(f->key)); });
    motor_cierra();
    if (!o.parar() && !o.grandes.empty()) {
        bool cabe = false;
        std::string cuales = "shaders que piden mas memoria: " + std::to_string(o.grandes.size());
        for (size_t i = 0; i < o.grandes.size() && i < 12; i++) { char t[20]; snprintf(t, sizeof(t), " %016llx", (unsigned long long)o.grandes[i]->key); cuales += t; }
        core::trace(cuales.c_str());
        for (size_t mb : {2200, 1800, 1400, 900}) if ((cabe = motor_inicia(juntos, mb << 20))) break;
        std::unordered_set<const Fila*> g(o.grandes.begin(), o.grandes.end());
        o.ultima = true;
        if (cabe) vuelta(juntos, [&](const Fila* f) { return g.count(f) != 0; });
        else o.mal(tr_ui("No alcanza la memoria.", "There is not enough memory."));
    }
    motor_cierra();
    bool ok = !fclose(out);
    if (o.fail) res.err = o.err;
    else if (!ok) res.err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card.");
    else if (stop && done < pide) {
        res.rc = 1;
        // Lo hecho hasta aquí ya se usa. Los que calculan posiciones van juntos con los de su archivo: dos pasadas del mismo
        // dibujo con cuentas distintas parpadean. Los que falten por eso siguen en el avance.
        hecho.clear();
        read_progress(hecho, fin);
        auto grupo = [&](uint32_t i) { return (i < r.n1 ? 0u : i < r.n2 ? 1u << 16 : 2u << 16) | r.f[i].file; };
        std::unordered_set<uint32_t> cortado;
        for (uint32_t i = 0; i < r.n; i++) if (!r.f[i].stage && !tiene.bien.count(r.f[i].key) && !hecho.count(r.f[i].key)) cortado.insert(grupo(i));
        std::unordered_map<uint64_t, Hecho> van_ya, quedan;
        for (uint32_t i = 0; i < r.n; i++) if (auto x = hecho.find(r.f[i].key); x != hecho.end()) (!x->second.size || (!r.f[i].stage && cortado.count(grupo(i))) ? quedan : van_ya).insert(*x);
        std::string e;
        if (r.base && !van_ya.empty() && assemble(game, van_ya, !tiene.nuestros && tiene.propios < r.n1 * 9ull / 10, res.made, e)) deja(quedan);
        if (!e.empty()) core::trace(("pausa: " + e).c_str());
    }
    else {
        hecho.clear();
        read_progress(hecho, fin);
        uint32_t made = 0;
        for (uint32_t i = 0; i < hasta; i++) if (toca(r.f[i])) { auto x = hecho.find(r.f[i].key); made += x != hecho.end() && x->second.size; }
        res.skipped = pide - std::min(pide, made);
        const bool ajenos = !tiene.nuestros && tiene.propios < r.n1 * 9ull / 10; // los que había no eran estos: se guardan
        // Si casi nada salió, algo está mal en esta copia: mejor no tocar lo que ya funciona.
        if (made < pide * 9ull / 10) { res.err = tr_ui("Solo salieron ", "Only ") + std::to_string(made) + tr_ui(" de ", " of ") + std::to_string(pide) + tr_ui(". No cambié nada.", " could be made. Nothing was changed."); unlink(kHecho.c_str()); }
        else if (assemble(game, hecho, ajenos, res.made, res.err)) {
            res.rc = 0;
            unlink(kHecho.c_str());
            if (solo) anota(r, fix, tiene.faltan - tiene.mueven_no, tiene.distintos - (tiene.mueven - tiene.mueven_no), res.skipped, tiene.nuestros, tiene.resto, 0, 0);
            else anota(r, fix, 0, 0, res.skipped, true, rest ? 0 : tiene.resto, 0, 0); // los que no salieron no se vuelven a pedir hasta que cambie la receta
        }
    }
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return res;
}

// Estos shaders leen las direcciones con la tabla que trae el juego desde la Prueba 130: con una más vieja no se ve bien.
// Al volver a una vieja se guardan aparte, y al actualizar regresan, sin hacerlos otra vez.
void fit(const std::string& game, bool newer) {
    if (game.empty() || title::running() == title::Game) return;
    const std::string fix = game + "/shaders.fix.pack";
    if (!newer) {
        if (!core::exists(fix) || check(game).state != Done) return;
        unlink(kGuardado.c_str());
        core::trace(cable::mueve(fix.c_str(), kGuardado.c_str()) ? "shaders: no se pudieron apartar" : "shaders: apartados, la version es vieja");
    } else if (core::exists(kGuardado)) {
        if (core::exists(fix)) {
            if (!core::exists(kPropio) && !core::exists(kSinPropio)) cable::mueve(fix.c_str(), kPropio.c_str());
            else unlink(fix.c_str());
        }
        core::trace(cable::mueve(kGuardado.c_str(), fix.c_str()) ? "shaders: no regresaron" : "shaders: de vuelta");
    }
}

// Las listas con las que el juego lee los shaders antes de que hagan falta. Las escribe él mismo al jugar; sin ellas las
// primeras partidas dan tirones. Solo se ponen las que no estén.
void lists(const std::string& game) {
    static const char* const names[3] = {"/shaders-order-base.txt", "/shaders-order.txt", "/shaders-warm.txt"};
    if (std::all_of(names, names + 3, [&](const char* n) { return core::exists(game + n); })) return;
    const unsigned long long z = ZSTD_getFrameContentSize(kListas, kListasSize);
    if (z < 20 || z > (16u << 20)) return;
    Bytes b(z);
    if (ZSTD_decompress(b.data(), z, kListas, kListasSize) != z || memcmp(b.data(), "GDLISTA1", 8)) return;
    size_t at = 20;
    for (int i = 0; i < 3; i++) {
        const uint32_t n = *(const uint32_t*)&b[8 + 4 * i];
        if (at + n > z) return;
        if (!core::exists(game + names[i])) core::write_file(game + names[i], Bytes(b.begin() + at, b.begin() + at + n));
        at += n;
    }
}

bool undo(const std::string& game, std::string& err) {
    std::string fix = game + "/shaders.fix.pack";
    if (title::running() == title::Game) { err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return false; }
    if (core::exists(kPropio)) {
        unlink(fix.c_str());
        if (cable::mueve(kPropio.c_str(), fix.c_str())) { err = tr_ui("No se pudieron poner los de antes.", "Could not restore your previous shaders."); return false; }
        core::write_file(kMios, Bytes{'1'});
        return true;
    }
    if (!core::exists(kSinPropio)) { err = tr_ui("No hay shaders guardados.", "There are no saved shaders."); return false; }
    unlink(fix.c_str());
    unlink(kSinPropio.c_str());
    return true;
}
} // namespace rapidos
