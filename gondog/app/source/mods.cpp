#include "language.hpp"
// Personaje: Malon, texturas completas de Link y suelo nítido, hechos aquí con la copia del juego de cada quien.
// Cada mods/<nombre>.pack trae archivos enteros que el NSP sirve en lugar de los del juego (o2n/romfs.h O2N_MODF_MAGIC).
// Portado de trasplante.py, tunicas.py, paquetes.py y suelo.py. No sale nada de la consola.
#include <sys/stat.h>
#include <unistd.h>
#include <zstd.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>

#ifdef __SWITCH__
#include <switch.h>
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

#include "core.hpp"
#include "fres.hpp"
extern "C" {
#include "o2n/texdiet.h"
}

namespace mods {
namespace {
using core::Bytes;
constexpr uint32_t kEntry = 0x120, kFiles = 1024, kFloorEach = 1000;
constexpr int kFloors = 5;
const char* const kLink[] = {"Player_Adult", "Player_Child", "Player_Child_Op"};
const char* const kMalon[] = {"Npc_Hylia_WN_Malon_Adult", "Npc_Hylia_WC_Malon_Child", "Npc_Hylia_WC_Malon_Child"};
const char* const kSuits[] = {"Armor_Adult_Goron", "Armor_Adult_Zora"};

const char* small_error() { return tr_ui("Esos archivos ya están comprimidos. Hacen falta los originales, de antes de comprimir.", "These files are already compressed. Select the original files from your computer."); }
struct Stopped {};
uint64_t free_space(const std::string& p) {
#ifdef _WIN32
    ULARGE_INTEGER n;
    return GetDiskFreeSpaceExA(p.c_str(), &n, nullptr, nullptr) ? n.QuadPart : UINT64_MAX;
#else
    struct statvfs fs;
    return statvfs(p.c_str(), &fs) ? UINT64_MAX : (uint64_t)fs.f_bavail * fs.f_frsize;
#endif
}
[[noreturn]] void fail(const std::string& s) { throw std::runtime_error(s); }
template <class T> T rd(const uint8_t* p) { T v; memcpy(&v, p, sizeof(T)); return v; }
template <class T> void wr(uint8_t* p, T v) { memcpy(p, &v, sizeof(T)); }
bool ends(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && !s.compare(s.size() - n, n, e); }
bool starts(const std::string& s, const char* e) { return !s.compare(0, strlen(e), e); }
std::string model(const std::string& n) { return "Model/" + n + "." + n + ".bfres"; }
std::string pack_path(const std::string& game, const std::string& n) { return game + "/mods/" + n + ".pack"; }
std::string floor_name(int i) { return "suelo-" + std::to_string(i); }
uint64_t fnv(const uint8_t* p, size_t n) {
    uint64_t h = 0xCBF29CE484222325ull;
    while (n--) h = (h ^ *p++) * 0x100000001B3ull;
    return h;
}
uint32_t crc32_of(const std::string& s) {
    uint32_t c = ~0u;
    for (uint8_t b : s) {
        c ^= b;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

// Los archivos del juego que hacen falta, desde su imagen.
struct Game {
    std::shared_ptr<diet::Opened> img;
    struct Ent { uint64_t off, size; };
    std::map<std::string, Ent> f; // Tex/ y Model/, el diccionario y la tabla de tamaños
    std::string table;
    Bytes dic; // ZsDic.pack
    std::map<uint32_t, std::pair<size_t, size_t>> dics;
    ZSTD_DCtx* dc = ZSTD_createDCtx();
    ZSTD_CCtx* cc = ZSTD_createCCtx();

    explicit Game(std::shared_ptr<diet::Opened> image) : img(std::move(image)) {
        if (!img) fail(tr_ui("No encuentro la imagen del juego.", "GonDog couldn’t find the game image."));
        const O2nDietIo& io = *img->io;
        uint8_t h[0x50];
        if (io.size < sizeof(h) || io.read(io.ctx, 0, h, sizeof(h)) || rd<uint64_t>(h) != 0x50) fail(tr_ui("La imagen del juego no se entiende.", "GonDog doesn’t recognize this game image format."));
        Bytes dt = raw(rd<uint64_t>(h + 0x18), rd<uint64_t>(h + 0x20)), ft = raw(rd<uint64_t>(h + 0x38), rd<uint64_t>(h + 0x40));
        const uint64_t data = rd<uint64_t>(h + 0x48);
        std::map<uint32_t, std::string> want; // carpetas: solo estas interesan
        for (uint64_t e = 0; e + 0x18 <= dt.size();) {
            uint32_t n = rd<uint32_t>(&dt[e + 0x14]);
            if (n > dt.size() - e - 0x18) fail(tr_ui("La tabla de carpetas del juego está dañada.", "The directory table is damaged."));
            std::string name((char*)&dt[e] + 0x18, n);
            uint32_t up = rd<uint32_t>(&dt[e]);
            if (up == 0 && e && (name == "Tex" || name == "Model" || name == "Pack" || name == "System")) want[e] = name + "/";
            auto p = want.find(up);
            if (up && p != want.end() && p->second == "System/" && name == "Resource") want[e] = "System/Resource/";
            e += 0x18 + ((n + 3ull) & ~3ull);
        }
        for (uint64_t e = 0; e + 0x20 <= ft.size();) {
            uint32_t n = rd<uint32_t>(&ft[e + 0x1C]);
            if (n > ft.size() - e - 0x20) fail(tr_ui("La tabla de archivos del juego está dañada.", "The file table is damaged."));
            auto d = want.find(rd<uint32_t>(&ft[e]));
            if (d != want.end()) {
                std::string name((char*)&ft[e] + 0x20, n);
                const std::string& w = d->second;
                if (w == "Tex/" || w == "Model/" || (w == "Pack/" && name == "ZsDic.pack.zs") || (w[0] == 'S' && starts(name, "ResourceSizeTable"))) {
                    f[w + name] = {data + rd<uint64_t>(&ft[e + 8]), rd<uint64_t>(&ft[e + 0x10])};
                    if (w[0] == 'S' && w.size() > 7) table = w + name;
                }
            }
            e += 0x20 + ((n + 3ull) & ~3ull);
        }
        if (table.empty() || !f.count("Pack/ZsDic.pack.zs")) fail(tr_ui("Faltan archivos en la imagen del juego.", "Required files are missing from the game image."));
        dic = plain(packed("Pack/ZsDic.pack.zs"));
        if (dic.size() < 0x20 || memcmp(&dic[0], "SARC", 4)) fail(tr_ui("Los diccionarios del juego no se entienden.", "GonDog doesn’t recognize this compression dictionary."));
        uint64_t at = rd<uint32_t>(&dic[0xC]);
        for (uint32_t i = 0, n = rd<uint16_t>(&dic[0x1A]); i < n && 0x30 + 16ull * i <= dic.size(); i++) {
            uint64_t s = at + rd<uint32_t>(&dic[0x28 + 16 * i]), e = at + rd<uint32_t>(&dic[0x2C + 16 * i]);
            if (s < e && e <= dic.size()) dics[ZSTD_getDictID_fromDict(&dic[s], e - s)] = {s, e - s};
        }
    }
    ~Game() { ZSTD_freeDCtx(dc); ZSTD_freeCCtx(cc); }
    Game(const Game&) = delete;

    Bytes raw(uint64_t off, uint64_t n) const {
        const O2nDietIo& io = *img->io;
        if (!n || n > (256u << 20) || off > io.size || n > io.size - off) fail(tr_ui("La copia del juego está incompleta.", "Some game files are missing or incomplete."));
        Bytes b(n);
        if (io.read(io.ctx, off, b.data(), n)) fail(tr_ui("No se pudo leer el juego de la SD.", "Could not read the game from the SD card."));
        return b;
    }
    Bytes packed(const std::string& p) const {
        auto it = f.find(p);
        if (it == f.end()) fail(tr_ui("Tu copia del juego no tiene ", "Your copy is missing ") + p + ".");
        return raw(it->second.off, it->second.size);
    }
    std::pair<const uint8_t*, size_t> dict(uint32_t id) const {
        if (!id) return {nullptr, 0};
        auto it = dics.find(id);
        if (it == dics.end()) fail(tr_ui("Falta un diccionario del juego.", "A required compression dictionary is missing."));
        return {&dic[it->second.first], it->second.second};
    }
    Bytes plain(const Bytes& z) const {
        unsigned long long n = ZSTD_getFrameContentSize(z.data(), z.size());
        if (n == ZSTD_CONTENTSIZE_ERROR || n == ZSTD_CONTENTSIZE_UNKNOWN || n > (256u << 20)) fail(tr_ui("Un archivo del juego no se entiende.", "GonDog doesn’t recognize this file format."));
        Bytes b(n);
        auto d = dict(ZSTD_getDictID_fromFrame(z.data(), z.size()));
        if (ZSTD_decompress_usingDict(dc, b.data(), n, z.data(), z.size(), d.first, d.second) != n) fail(tr_ui("Un archivo del juego está dañado. Copia otra vez desde tu PC los cinco de romfs.o2n-image: 0, 1, 2, 3 y 4.", "A game file is damaged. Restore all five original files (0 through 4) in romfs.o2n-image from your computer."));
        return b;
    }
    // Lo que ocupa descomprimido, sin descomprimirlo. 0 si no está.
    uint64_t plain_size(const std::string& p) const {
        auto it = f.find(p);
        if (it == f.end()) return 0;
        Bytes h = raw(it->second.off, std::min<uint64_t>(18, it->second.size));
        unsigned long long n = ZSTD_getFrameContentSize(h.data(), h.size());
        return n >= ZSTD_CONTENTSIZE_ERROR ? 0 : n;
    }
    // Comprimido al estilo del archivo que reemplaza: su diccionario y, como mucho, su ventana.
    Bytes pack_like(const Bytes& old, const Bytes& b, int level) const {
        ZSTD_CCtx_reset(cc, ZSTD_reset_session_and_parameters);
        ZSTD_CCtx_setParameter(cc, ZSTD_c_compressionLevel, level);
        if (old.size() > 5 && !(old[4] >> 5 & 1)) ZSTD_CCtx_setParameter(cc, ZSTD_c_windowLog, std::min(10 + (old[5] >> 3), 27));
        ZSTD_CCtx_setParameter(cc, ZSTD_c_checksumFlag, 0);
        auto d = dict(ZSTD_getDictID_fromFrame(old.data(), old.size()));
        if (d.first) ZSTD_CCtx_loadDictionary(cc, d.first, d.second);
        Bytes out(ZSTD_compressBound(b.size()));
        size_t n = ZSTD_compress2(cc, out.data(), out.size(), b.data(), b.size());
        if (ZSTD_isError(n)) fail(tr_ui("Falta memoria. Abre GonDog manteniendo R al abrir un juego.", "Not enough memory. Hold R while starting a game, then select GonDog from the Homebrew Menu."));
        out.resize(n);
        if (plain(out) != b) fail(tr_ui("Un archivo quedó mal comprimido.", "Could not compress the file."));
        return out;
    }
};

// Un paquete en construcción: cabecera con sitio para todas las entradas, y los archivos detrás.
struct Pack {
    std::string path, tmp;
    FILE* f;
    Bytes head = Bytes(16 + kEntry * kFiles);
    uint32_t n = 0;
    uint64_t at = head.size();
    Pack(const std::string& game, const std::string& name) : path(pack_path(game, name)), tmp(path + ".nuevo") {
        f = fopen(tmp.c_str(), "wb");
        if (!f || fwrite(head.data(), 1, head.size(), f) != head.size()) full();
    }
    ~Pack() {
        if (!f) return;
        fclose(f);
        unlink(tmp.c_str());
    }
    [[noreturn]] void full() { fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available.")); }
    void entry(const std::string& name, uint64_t len, uint64_t was) {
        if (n == kFiles || name.size() > 0xFE) fail(tr_ui("Demasiados archivos.", "There are too many files to process."));
        uint8_t* e = &head[16 + kEntry * n++];
        memcpy(e, name.data(), name.size());
        wr<uint64_t>(e + 0x100, len);
        wr<uint64_t>(e + 0x108, at);
        wr<uint64_t>(e + 0x110, was);
    }
    void add(const std::string& name, const Bytes& b) {
        static const uint8_t zero[0x4000] = {};
        uint64_t a = (at + 0x3FFF) & ~0x3FFFull;
        if (fwrite(zero, 1, a - at, f) != a - at || fwrite(b.data(), 1, b.size(), f) != b.size()) full();
        at = a;
        entry(name, b.size(), 0);
        at += b.size();
    }
    // La tabla de tamaños va al final, sin poner: con was = 1 el NSP rechaza el paquete hasta que pase seal().
    void close(const std::string& table) {
        const uint8_t none = 0;
        if (fwrite(&none, 1, 1, f) != 1) full();
        entry(table, 1, 1);
        memcpy(&head[0], "O2NMODF1", 8);
        wr<uint32_t>(&head[8], n);
        wr<uint32_t>(&head[12], kEntry);
        bool ok = !fseeko(f, 0, SEEK_SET) && fwrite(head.data(), 1, head.size(), f) == head.size() && !fflush(f) && !fsync(fileno(f));
        ok = !fclose(f) && ok;
        f = nullptr;
        if (ok) {
            unlink(path.c_str()); // en la SD, rename no reemplaza
            ok = !rename(tmp.c_str(), path.c_str());
        }
        if (!ok) { unlink(tmp.c_str()); full(); }
    }
};

// Un paquete ya hecho (aquí, o en la PC con paquetes.py): sus archivos y lo que ocupan descomprimidos.
struct Done {
    struct Ent { std::string name; uint64_t len, at, was, check; };
    std::vector<Ent> e;
    std::string path;
    bool load(const std::string& p, uint64_t* file_size = nullptr) {
        path = p;
        e.clear();
        FILE* f = fopen(p.c_str(), "rb");
        if (!f) return false;
        uint8_t h[16];
        uint32_t n = fread(h, 1, 16, f) == 16 && !memcmp(h, "O2NMODF1", 8) && rd<uint32_t>(h + 12) == kEntry ? rd<uint32_t>(h + 8) : 0;
        Bytes t(n && n <= kFiles ? kEntry * (size_t)n : 0);
        bool ok = !t.empty() && fread(t.data(), 1, t.size(), f) == t.size() && !fseeko(f, 0, SEEK_END);
        uint64_t size = ok ? ftello(f) : 0;
        fclose(f);
        for (uint32_t i = 0; ok && i < n; i++) {
            const uint8_t* q = &t[kEntry * i];
            e.push_back({std::string((char*)q, strnlen((char*)q, 0xFF)), rd<uint64_t>(q + 0x100), rd<uint64_t>(q + 0x108), rd<uint64_t>(q + 0x110), rd<uint64_t>(q + 0x118)});
            ok = e.back().at <= size && e.back().len <= size - e.back().at;
        }
        if (file_size) *file_size = size;
        return ok && e.size() > 1 && starts(e.back().name, "System/Resource/");
    }
};

struct Table {
    Bytes t;
    std::map<std::string, uint32_t> name;
    uint32_t ncrc;
    explicit Table(Bytes b) : t(std::move(b)) {
        if (t.size() < 22 || memcmp(&t[0], "RESTBL", 6)) fail(tr_ui("La tabla de tamaños del juego no se entiende.", "GonDog doesn’t recognize this file size table."));
        uint32_t k = rd<uint32_t>(&t[10]), n = rd<uint32_t>(&t[18]);
        ncrc = rd<uint32_t>(&t[14]);
        uint64_t o = 22 + 8ull * ncrc;
        if (k > 1024 || o + n * (k + 4ull) > t.size()) fail(tr_ui("La tabla de tamaños del juego no se entiende.", "GonDog doesn’t recognize this file size table."));
        for (uint32_t i = 0; i < n; i++, o += k + 4) name[std::string((char*)&t[o], strnlen((char*)&t[o], k))] = o + k;
    }
    uint8_t* at(const std::string& p) {
        auto it = name.find(p);
        if (it != name.end()) return &t[it->second];
        uint32_t c = crc32_of(p), a = 0, b = ncrc;
        while (a < b) {
            uint32_t m = a + (b - a) / 2, e = rd<uint32_t>(&t[22 + 8ull * m]);
            if (e == c) return &t[26 + 8ull * m];
            if (e < c) a = m + 1; else b = m;
        }
        return nullptr;
    }
    uint32_t get(const std::string& p) { uint8_t* q = at(p); return q ? rd<uint32_t>(q) : 0; }
    void set(const std::string& p, int64_t v) { if (uint8_t* q = at(p); q && v > 0) wr<uint32_t>(q, (uint32_t)v); }
};

std::vector<std::string> all_packs() {
    std::vector<std::string> v = {"malon", "personajes-alta"};
    for (int i = 1; i <= kFloors; i++) v.push_back(floor_name(i));
    return v;
}
bool matches(const Done& p, const Bytes& table) {
    return p.e.back().was == table.size() && p.e.back().check == fnv(table.data(), std::min<size_t>(4096, table.size()));
}

// La tabla de tamaños de cada paquete, sobre la que tiene el juego AHORA. Comprimir texturas la cambia, y el NSP
// rechaza un paquete hecho sobre otra. La nueva se agrega al final y luego se cambian 32 bytes: si se va la luz
// queda la de antes.
// Lo que pide cada archivo no cambia al comprimir: si el paquete ya tuvo tabla, sus valores se copian de ella. Y al
// crearlo aquí ya se saben sus tamaños (known). Lo demás hay que leerlo: miles de saltos en la SD, minutos.
struct Sizes { uint64_t now = 0, was = 0; }; // descomprimido: el del paquete y el que tiene el juego (0: sin saber)
using Known = std::map<std::string, Sizes>;
void seal(const std::string& game, const Game& g, const Known& known = {}) {
    const Bytes old = g.packed(g.table);
    std::map<std::string, Done> have;
    bool stale = false;
    for (auto& n : all_packs()) {
        Done d;
        if (!d.load(pack_path(game, n))) continue;
        stale = stale || !matches(d, old);
        have[n] = d;
    }
    if (!stale) return;
    Table t(g.plain(old));
    auto grow = [&](const Done& d, bool raise) {
        FILE* f = fopen(d.path.c_str(), "rb");
        const Done::Ent& last = d.e.back();
        if (f && last.was > 1 && last.len < (16u << 20)) {
            Bytes z(last.len);
            if (!fseeko(f, last.at, SEEK_SET) && fread(z.data(), 1, z.size(), f) == z.size()) {
                fclose(f);
                Table had(g.plain(z));
                for (size_t i = 0; i + 1 < d.e.size(); i++) {
                    std::string key = d.e[i].name.substr(0, d.e[i].name.size() - 3);
                    uint32_t v = had.get(key);
                    t.set(key, raise ? std::max(v, t.get(key)) : v);
                }
                return;
            }
        }
        for (size_t i = 0; f && i + 1 < d.e.size(); i++) {
            auto k0 = known.find(d.e[i].name);
            unsigned long long now = k0 == known.end() ? 0 : k0->second.now;
            if (!now) {
                uint8_t h[18] = {};
                size_t n = std::min<uint64_t>(18, d.e[i].len);
                if (fseeko(f, d.e[i].at, SEEK_SET) || fread(h, 1, n, f) != n) { fclose(f); f = nullptr; break; }
                now = ZSTD_getFrameContentSize(h, n);
                if (now >= ZSTD_CONTENTSIZE_ERROR) continue;
            }
            const uint64_t before = k0 != known.end() && k0->second.was ? k0->second.was : g.plain_size(d.e[i].name);
            std::string key = d.e[i].name.substr(0, d.e[i].name.size() - 3); // sin .zs
            int64_t was = t.get(key), v = was + (int64_t)now - (int64_t)before;
            for (int k = 0; k < 3; k++) { // un modelo cambiado pide lo del que pida más de los dos
                std::string q = model(kMalon[k]);
                if (key != model(kLink[k])) continue;
                int64_t a = was - (int64_t)g.plain_size(key + ".zs"), b = (int64_t)t.get(q) - (int64_t)g.plain_size(q + ".zs");
                v = (int64_t)now + std::max(a, b) + 0x2000;
            }
            t.set(key, raise ? std::max(v, was) : v);
        }
        if (!f) fail(tr_ui("No se pudo leer ", "Could not read ") + d.path);
        fclose(f);
    };
    auto write = [&](const Done& d, const Bytes& z) {
        static const uint8_t zero[0x4000] = {};
        FILE* f = fopen(d.path.c_str(), "r+b");
        bool ok = f && !fseeko(f, 0, SEEK_END);
        uint64_t end = ok ? ftello(f) : 0, at = (end + 0x3FFF) & ~0x3FFFull;
        ok = ok && fwrite(zero, 1, at - end, f) == at - end && fwrite(z.data(), 1, z.size(), f) == z.size() && !fflush(f) && !fsync(fileno(f));
        uint8_t w[32];
        wr<uint64_t>(w, z.size());
        wr<uint64_t>(w + 8, at);
        wr<uint64_t>(w + 16, old.size());
        wr<uint64_t>(w + 24, fnv(old.data(), std::min<size_t>(4096, old.size())));
        ok = ok && !fseeko(f, 16 + kEntry * (d.e.size() - 1) + 0x100, SEEK_SET) && fwrite(w, 1, 32, f) == 32 && !fflush(f) && !fsync(fileno(f));
        ok = f && !fclose(f) && ok;
        if (!ok) fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available."));
    };
    // Malon y Alta comparten una; la del suelo, que va primero en game.ini, sirve para todos.
    for (const char* n : {"malon", "personajes-alta"})
        if (have.count(n)) grow(have[n], true);
    Bytes z = g.pack_like(old, t.t, 9);
    for (const char* n : {"malon", "personajes-alta"})
        if (have.count(n)) write(have[n], z);
    if (!have.count(floor_name(kFloors))) return; // el suelo a medias no se usa
    for (int i = 1; i <= kFloors; i++) grow(have[floor_name(i)], false);
    z = g.pack_like(old, t.t, 9);
    for (int i = 1; i <= kFloors; i++) write(have[floor_name(i)], z);
}

// Marca de «no recortar»: un nivel menos en la ficha de cada textura (nvn.c tex_cut). false: no es de las simples.
bool each_texture(Bytes& d, uint32_t least, bool mark) {
    if (d.size() < 0x60 || memcmp(&d[0], "BNTX", 4)) return false;
    uint64_t n = rd<uint32_t>(&d[0x24]), arr = rd<uint64_t>(&d[0x28]);
    if (!n || arr > d.size() || n * 8 > d.size() - arr) return false;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t o = rd<uint64_t>(&d[arr + 8 * i]);
        if (o > d.size() || d.size() - o < 0x90) return false;
        uint32_t mips = rd<uint16_t>(&d[o + 0x16]), side = std::max(rd<uint32_t>(&d[o + 0x24]), rd<uint32_t>(&d[o + 0x28]));
        if (d[o + 0x5C] != 1 || rd<uint32_t>(&d[o + 0x30]) != 1 || !side || mips != 32u - __builtin_clz(side) || mips < least) return false;
        if (mark) wr<uint16_t>(&d[o + 0x16], mips - 1);
    }
    return true;
}
// Lo que ocuparía tal como la deja el recorte de siempre.
size_t cut_size(Bytes d, uint32_t limit) {
    int64_t m = o2n_diet_bntx(d.data(), d.size(), limit);
    return m > 0 ? m : d.size();
}

struct Job {
    const std::string& game;
    Game& g;
    Game& src; // de donde salen las texturas enteras
    uint32_t limit;
    std::atomic<uint64_t>&done, &total;
    const std::atomic<bool>& stop;
    Known known = {};
    // was: lo que ocupa en la copia de donde salió, que solo es la del juego si no viene de la PC.
    void note(const std::string& name, uint64_t now, uint64_t was) { known[name] = {now, &src == &g ? was : 0}; }
    void tick(uint64_t n) {
        done += n;
        if (stop) throw Stopped();
    }

    void malon() {
        Pack p(game, "malon");
        for (int k = 0; k < 3; k++) {
            std::string to = model(kLink[k]) + ".zs";
            Bytes old = g.packed(to);
            p.add(to, g.pack_like(old, fres::transplant(g.plain(old), g.plain(g.packed(model(kMalon[k]) + ".zs"))), 9));
            tick(0);
        }
        for (const char* s : kSuits) { // ella conserva su vestido
            std::string to = model(s) + ".zs";
            Bytes old = g.packed(to);
            p.add(to, g.pack_like(old, fres::hide(g.plain(old)), 9));
        }
        p.close(g.table);
    }
    std::set<std::string> hd_names() {
        std::set<std::string> use;
        for (auto& [path, e] : g.f) {
            if (!starts(path, "Model/") || !ends(path, ".bfres.zs") || ends(path, ".anim.bfres.zs")) continue;
            std::string n = path.substr(6), base = n.substr(0, n.find('.'));
            bool ok = starts(n, "Armor_Adult") || starts(n, "Armor_Child");
            for (auto v : {kLink, kMalon})
                for (int k = 0; k < 3; k++) ok = ok || base == v[k];
            if (!ok) continue;
            for (auto& s : fres::strings(g.plain(g.packed(path))))
                if (g.f.count("Tex/" + s + ".bntx.zs")) use.insert("Tex/" + s + ".bntx.zs");
            tick(0);
        }
        return use;
    }
    bool hd(const std::set<std::string>& use) {
        Pack p(game, "personajes-alta");
        for (auto& t : use) {
            Bytes z = src.packed(t), d = src.plain(z);
            size_t cut = cut_size(d, limit);
            if (cut < d.size() && each_texture(d, 5, false)) {
                each_texture(d, 5, true);
                p.add(t, g.pack_like(z, d, 9));
                note(t, d.size(), d.size());
            }
            tick(z.size());
        }
        if (p.n < 50) return false; // las que tiene ya están recortadas
        p.close(g.table);
        return true;
    }
    static uint32_t floor_cap(const std::string& path) { // 0: no es del suelo
        if (!ends(path, ".bntx.zs")) return 0;
        std::string f = path.substr(4), l = f;
        for (char& c : l) c = tolower((unsigned char)c);
        bool is = starts(l, "land_");
        for (const char* w : {"ground", "floor", "stone", "rock", "brick", "pave", "road", "soil", "sand", "cliff", "concrete", "tile", "wall", "stair",
                              "gravel", "dirt", "moss", "pillar"})
            is = is || l.find(w) != std::string::npos;
        for (const char* w : {"enemy", "npc_", "player", "armor", "_far_", "cityfar", "partsfar"}) is = is && l.find(w) == std::string::npos;
        if (!is) return 0;
        std::string s = f.substr(0, f.size() - 8) + ".";
        for (size_t i = 0; i + 4 < s.size(); i++)
            if (s[i] == '_' && (s[i + 4] == '.' || s[i + 4] == '_')) {
                if (!s.compare(i + 1, 3, "Alb")) return 512;
                if (!s.compare(i + 1, 3, "Nrm")) return 384;
            }
        return 0;
    }
    std::vector<std::string> floor_names(const std::set<std::string>& hd) {
        std::vector<std::string> v;
        for (auto& [path, e] : g.f)
            if (starts(path, "Tex/") && floor_cap(path) && !hd.count(path)) v.push_back(path);
        return v;
    }
    // Unas cuantas repartidas bastan para saber que esa copia ya no tiene las grandes.
    bool reduced(const std::vector<std::string>& names) {
        int big = 0, n = 0;
        for (size_t i = 0; i < names.size(); i += names.size() / 40 + 1, n++) {
            Bytes d = src.plain(src.packed(names[i]));
            big += cut_size(d, limit) < d.size();
            tick(0);
        }
        return big * 2 < n;
    }
    bool floor(const std::vector<std::string>& names) {
        size_t i = 0;
        for (int k = 1; k <= kFloors; k++) {
            Done was;
            if (was.load(pack_path(game, floor_name(k)))) { // de una pausa: sigue después de su última
                const std::string& last = was.e[was.e.size() - 2].name;
                for (; i < names.size() && names[i] <= last; i++) done += g.f[names[i]].size;
                continue;
            }
            Pack p(game, floor_name(k));
            for (; i < names.size() && p.n < kFloorEach; i++) {
                Bytes z = src.packed(names[i]), d = src.plain(z);
                tick(z.size());
                if (!each_texture(d, 6, false)) continue;
                size_t cut = cut_size(d, limit), whole = d.size();
                int64_t m = o2n_diet_bntx_cap(d.data(), d.size(), floor_cap(names[i]));
                if (m < 0) continue;
                if (m > 0) d.resize(m);
                if (d.size() <= cut) continue;
                if (!each_texture(d, 5, true)) fail(tr_ui("Una textura quedó mal: ", "Could not process texture ") + names[i]);
                p.add(names[i], g.pack_like(z, d, 6));
                note(names[i], d.size(), whole);
            }
            if (k < kFloors ? p.n < kFloorEach : !p.n || i < names.size()) return false; // recortadas, u otra versión del juego
            p.close(g.table);
        }
        return true;
    }
};

bool line_is_ours(const std::string& l) {
    for (const char* p : {"option = mod:", "option = tex:", "option = sue:", "mod = @mod:", "mod = @tex:", "mod = @sue:", "menu = Personaje ", "menu = Character "})
        if (starts(l, p)) return true;
    return false;
}
} // namespace

unsigned have(const std::string& game) {
    unsigned h = 0;
    auto is = [&](const std::string& n) { return core::exists(pack_path(game, n)); };
    if (is("malon")) h |= Malon;
    if (is("personajes-alta")) h |= Hd;
    bool all = true;
    for (int i = 1; i <= kFloors; i++) all = all && is(floor_name(i));
    return all ? h | Floor : h;
}

bool ini_ok(const Bytes& b) {
    std::string s = "\n" + std::string(b.begin(), b.end());
    return s.find("\nmenu = ") != std::string::npos && s.find("\nlive = ") != std::string::npos;
}
static Bytes menu_ini(const Bytes& b, unsigned h, bool english) {
    auto label = [english](const char* es, const char* en) { return english ? en : es; };
    if (!ini_ok(b)) return b; // un NSP viejo no abre con líneas que no conoce
    std::vector<std::string> v;
    std::string nl = "\n";
    for (size_t p = 0; p < b.size();) {
        size_t q = std::find(b.begin() + p, b.end(), '\n') - b.begin();
        std::string l(b.begin() + p, b.begin() + q);
        p = q + 1;
        if (!l.empty() && l.back() == '\r') { l.pop_back(); nl = "\r\n"; }
        if (!line_is_ours(l)) v.push_back(l);
    }
    std::vector<std::string> add;
    std::string menu = label("menu = Personaje", "menu = Character");
    if (h & Malon) { add.insert(add.end(), {label("option = mod:link on Modelo: Link", "option = mod:link on Model: Link"), label("option = mod:malon off Modelo: Malon", "option = mod:malon off Model: Malon")}); menu += " mod"; }
    if (h & Hd) { add.insert(add.end(), {label("option = tex:normal on Texturas: Normal", "option = tex:normal on Textures: Normal"), label("option = tex:alta off Texturas: Alta", "option = tex:alta off Textures: High")}); menu += " tex"; }
    if (h & Floor) {
        add.insert(add.end(), {label("option = sue:normal on Suelo: Normal", "option = sue:normal on Ground detail: Normal"), label("option = sue:nitido off Suelo: Nítido", "option = sue:nitido off Ground detail: Enhanced")});
        for (int i = 1; i <= kFloors; i++) add.push_back("mod = @sue:nitido " + floor_name(i));
        menu += " sue";
    }
    if (h & Malon) add.push_back("mod = @mod:malon malon");
    if (h & Hd) add.push_back("mod = @tex:alta personajes-alta");
    if (h) {
        auto is_menu = [](const std::string& l) { return starts(l, "menu = "); };
        auto last = std::find_if(v.rbegin(), v.rend(), is_menu).base();
        v.insert(last, menu);
        v.insert(std::find_if(v.begin(), v.end(), is_menu), add.begin(), add.end());
    }
    std::string s;
    for (auto& l : v) s += l + nl;
    return Bytes(s.begin(), s.end());
}

Bytes ini(const Bytes& b, unsigned h) {
    // El runtime traduce las etiquetas. El archivo no depende del idioma de la app.
    return menu_ini(b, h, false);
}

Info check(const std::string& game, diet::State d) {
    Info r;
    if (game.empty()) return r;
    r.image = d != diet::Unknown && d != diet::NoImage && d != diet::Halfway && d != diet::Mixed;
    Bytes b;
    r.version = core::read_file(game + "/game.ini", b) && ini_ok(b);
    r.have = have(game);
    r.originals = d == diet::Ready && !core::exists(game + "/texture-diet.list");
    // Las primeras versiones bilingües también guardaban etiquetas en inglés.
    r.listed = ini(b, r.have) == b || menu_ini(b, r.have, true) == b;
    if (r.have && r.image) try {
            Game g(diet::open_image(game));
            Bytes t = g.packed(g.table);
            for (auto& n : all_packs()) {
                Done p;
                if (core::exists(pack_path(game, n)) && (r.have & Floor || !starts(n, "suelo")) && (!p.load(pack_path(game, n)) || !matches(p, t))) r.fresh = false;
            }
        } catch (const std::exception&) { r.fresh = false; }
    return r;
}

std::string reseal(const std::string& game) {
    if (!have(game)) return "";
    try {
        Game g(diet::open_image(game));
        seal(game, g);
    } catch (const std::exception& e) { return e.what(); }
    return "";
}

Result run(const std::string& game, diet::State d, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop, std::shared_ptr<diet::Opened> originals) {
    Result r;
    if (title::running() == title::Game) { r.err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return r; }
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    try {
        Info in = check(game, d);
        if (originals) in.originals = true;
        if (!in.version) fail(tr_ui("Instala antes la Prueba 130 o una más nueva.", "Install Build 130 or later to use extras."));
        const uint64_t need = in.originals && !(in.have & Floor) ? 900ull << 20 : 80ull << 20;
        if (free_space(game) < need)
            fail(tr_ui("Hacen falta ", "You need ") + std::to_string(need >> 20) + tr_ui(" MB libres en la SD.", " MB of free space on the SD card."));
        core::make_dirs(game + "/mods");
        Game g(diet::open_image(game));
        std::unique_ptr<Game> other;
        if (originals) other = std::make_unique<Game>(originals);
        Job j{game, g, other ? *other : g, diet::limit(game), done, total, stop};
        // Uno dañado o de otro formato se hace otra vez.
        for (auto& n : all_packs()) {
            Done p;
            std::string f = pack_path(game, n);
            if (core::exists(f) && !p.load(f) && (n == "malon" || in.originals)) unlink(f.c_str());
        }
        unsigned h = have(game);
        if (!(h & Malon)) j.malon();
        if (in.originals && (h & (Hd | Floor)) != (Hd | Floor)) {
            auto use = j.hd_names();
            auto names = j.floor_names(use);
            if (other && j.reduced(names)) {
                r.err = small_error();
                names.clear();
            }
            const bool go = r.err.empty();
            uint64_t all = 0;
            for (auto& n : names) all += g.f[n].size;
            if (!(h & Hd)) for (auto& n : use) all += g.f[n].size;
            total = all;
            if (go && !(h & Hd)) j.hd(use);
            if (go && !(h & Floor) && !j.floor(names))
                for (int i = 1; i <= kFloors; i++) unlink(pack_path(game, floor_name(i)).c_str());
            // Con las enteras delante y algo sin hacer, mejor parar: comprimir después las borraría.
            if (!other && (have(game) & (Hd | Floor)) != (Hd | Floor) && !j.reduced(names))
                fail(tr_ui("No se pudieron crear las texturas altas o el suelo nítido.", "Could not prepare the high-resolution textures for Link or the ground."));
            if (go && other && (have(game) & (Hd | Floor)) != (Hd | Floor))
                r.err = small_error();
        }
        core::trace(tr_ui("adicionales: ultimos ajustes", "Finishing extras"));
        seal(game, g, j.known);
        core::trace(tr_ui("adicionales: listos", "Extras ready"));
        if (!core::update_ini(game)) fail(tr_ui("No se pudieron escribir los ajustes.", "Could not save your settings."));
        r.rc = 0;
    } catch (const Stopped&) {
        r.rc = 1;
        // Lo que ya quedó entero se puede usar.
        std::string e = reseal(game);
        if (!e.empty() || !core::update_ini(game)) { r.rc = -1; r.err = e.empty() ? tr_ui("No se pudieron escribir los ajustes.", "Could not save your settings.") : e; }
    } catch (const std::bad_alloc&) {
        r.err = tr_ui("Falta memoria. Abre GonDog manteniendo R al abrir un juego.", "Not enough memory. Hold R while starting a game, then select GonDog from the Homebrew Menu.");
    } catch (const std::exception& e) {
        r.err = e.what();
    }
    r.have = have(game);
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return r;
}
} // namespace mods
