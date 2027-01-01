#include "language.hpp"
// Personaje: Malon, texturas completas de Link y suelo nítido, hechos aquí con la copia del juego de cada quien.
// Cada mods/<nombre>.pack trae archivos enteros que el NSP sirve en lugar de los del juego (o2n/romfs.h O2N_MODF_MAGIC).
// Portado de trasplante.py, tunicas.py, paquetes.py y suelo.py. No sale nada de la consola.
#include <sys/stat.h>
#include <unistd.h>
#include <zstd.h>
#include <dirent.h>
#if !defined(GONDOG_PC) || defined(GD_PC)
#include <archive.h>
#include <archive_entry.h>
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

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
#include "cable.hpp"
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
    std::map<std::string, Ent> f; // Tex/, Model/ y Shader/, el diccionario y la tabla de tamaños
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
            if (up == 0 && e && (name == "Tex" || name == "Model" || name == "Pack" || name == "System" || name == "Shader" || name == "UI")) want[e] = name + "/";
            auto p = want.find(up);
            if (up && p != want.end() && p->second == "System/" && name == "Resource") want[e] = "System/Resource/";
            if (up && p != want.end() && ((p->second == "UI/" && name == "Tex") || (p->second == "UI/Tex/" && starts(name, "Icon")))) want[e] = p->second + name + "/"; // los dibujos del menú
            e += 0x18 + ((n + 3ull) & ~3ull);
        }
        for (uint64_t e = 0; e + 0x20 <= ft.size();) {
            uint32_t n = rd<uint32_t>(&ft[e + 0x1C]);
            if (n > ft.size() - e - 0x20) fail(tr_ui("La tabla de archivos del juego está dañada.", "The file table is damaged."));
            auto d = want.find(rd<uint32_t>(&ft[e]));
            if (d != want.end()) {
                std::string name((char*)&ft[e] + 0x20, n);
                const std::string& w = d->second;
                if (w == "Tex/" || w == "Model/" || w == "Shader/" || starts(w, "UI/Tex/Icon") || (w == "Pack/" && name == "ZsDic.pack.zs") || (w == "System/Resource/" && starts(name, "ResourceSizeTable"))) {
                    f[w + name] = {data + rd<uint64_t>(&ft[e + 8]), rd<uint64_t>(&ft[e + 0x10])};
                    if (w == "System/Resource/") table = w + name;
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
        cable::need(p, 0, 16 + kEntry * (uint64_t)kFiles);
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
// Los de siempre, los que trajo la persona y el de árboles de las versiones de prueba.
std::vector<std::string> packs_of(const std::string& game) {
    auto v = all_packs();
    v.push_back("arboles");
    for (auto& x : extras(game)) v.push_back(x.id);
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
    for (auto& n : packs_of(game)) {
        Done d;
        if (!d.load(pack_path(game, n))) continue;
        stale = stale || !matches(d, old);
        have[n] = d;
    }
    if (!stale) return;
    Table t(g.plain(old));
    auto grow = [&](Table& t, const Done& d, bool raise) {
        cable::need(d.path);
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
        cable::need(d.path);
        static const uint8_t zero[0x4000] = {};
        if (matches(d, old) && d.e.back().len == z.size()) { // la misma que ya tiene: nada que escribir
            Bytes had(z.size());
            FILE* q = fopen(d.path.c_str(), "rb");
            const bool same = q && !fseeko(q, d.e.back().at, SEEK_SET) && fread(had.data(), 1, had.size(), q) == had.size() && had == z;
            if (q) fclose(q);
            if (same) return;
        }
        // Dos sitios que se turnan, el de ahora no se toca: así el paquete no engorda con cada mod que se agrega.
        uint64_t base = 0;
        for (size_t k = 0; k + 1 < d.e.size(); k++) base = std::max(base, d.e[k].at + d.e[k].len);
        base = (base + 0x3FFF) & ~0x3FFFull;
        const Done::Ent& cur = d.e.back();
        const uint64_t at = base + z.size() <= cur.at ? base : (cur.at + cur.len + 0x3FFF) & ~0x3FFFull;
        FILE* f = fopen(d.path.c_str(), "r+b");
        bool ok = f && !fseeko(f, 0, SEEK_END);
        for (uint64_t end = ok ? ftello(f) : 0; ok && end < at;) { // hueco hasta el sitio, en ceros
            const size_t n = std::min<uint64_t>(at - end, sizeof(zero));
            ok = fwrite(zero, 1, n, f) == n;
            end += n;
        }
        ok = ok && !fseeko(f, at, SEEK_SET) && fwrite(z.data(), 1, z.size(), f) == z.size() && !fflush(f) && !fsync(fileno(f));
        uint8_t w[32];
        wr<uint64_t>(w, z.size());
        wr<uint64_t>(w + 8, at);
        wr<uint64_t>(w + 16, old.size());
        wr<uint64_t>(w + 24, fnv(old.data(), std::min<size_t>(4096, old.size())));
        ok = ok && !fseeko(f, 16 + kEntry * (d.e.size() - 1) + 0x100, SEEK_SET) && fwrite(w, 1, 32, f) == 32 && !fflush(f) && !fsync(fileno(f));
        if (ok) ftruncate(fileno(f), at + z.size()); // si no se puede, solo ocupa más
        ok = f && !fclose(f) && ok;
        if (!ok) fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available."));
    };
    // Malon y Alta comparten una; la del suelo, que va primero en game.ini, sirve para todos.
    bool any = false;
    for (const char* n : {"arboles", "malon", "personajes-alta"})
        if (have.count(n)) { grow(t, have[n], true); any = true; }
    Bytes z;
    if (any) z = g.pack_like(old, t.t, 9);
    for (const char* n : {"arboles", "malon", "personajes-alta"})
        if (have.count(n)) write(have[n], z);
    if (have.count(floor_name(kFloors))) { // el suelo a medias no se usa
        for (int i = 1; i <= kFloors; i++) grow(t, have[floor_name(i)], false);
        z = g.pack_like(old, t.t, 9);
        for (int i = 1; i <= kFloors; i++) write(have[floor_name(i)], z);
    }
    // Los de la persona van antes que todos en game.ini, cada uno con la de todos más lo suyo: lo que pesa un mod solo
    // se paga cuando está elegido.
    // Los de Extras van todos puestos a la vez, y a la vez que uno de Modelo: la suya lleva la de todos ellos.
    const auto mine = extras(game);
    for (auto& x : mine) if (x.extra && have.count(x.id)) grow(t, have[x.id], true);
    z.clear();
    for (auto& x : mine) {
        if (!x.extra || !have.count(x.id)) continue;
        if (z.empty()) z = g.pack_like(old, t.t, 9);
        write(have[x.id], z);
    }
    for (auto& x : mine) {
        if (x.extra || !have.count(x.id)) continue;
        Table own(t.t);
        grow(own, have[x.id], true);
        write(have[x.id], g.pack_like(old, own.t, 9));
    }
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
    if (l == "mod = @sue:normal arboles") return false; // de las versiones de prueba
    for (const char* p : {"option = mod:", "option = ext:", "option = tex:", "option = sue:", "mod = @mod:", "mod = @ext:", "mod = @tex:", "mod = @sue:", "menu = Personaje ", "menu = Character "})
        if (starts(l, p)) return true;
    return false;
}
// Lo que el NSP acepta (o2n/config.h). Desde la 202 su game.ini lo dice: «# topes: mods=16 opciones=128».
int most(const Bytes& b, const char* what, int old) {
    const std::string s(b.begin(), b.end());
    size_t a = s.find("# topes: "), e = s.find('\n', a), p = a == std::string::npos ? a : s.find(what, a);
    return p == std::string::npos || p > e ? old : std::max(old, atoi(s.c_str() + p + strlen(what)));
}
// ¿Le caben al NSP estos ajustes?
bool fits(const Bytes& b) {
    int lines = 0, options = 0;
    for (size_t p = 0; p < b.size(); p = std::find(b.begin() + p, b.end(), '\n') - b.begin() + 1) {
        const std::string l(b.begin() + p, b.begin() + std::min(p + 9, b.size()));
        lines += starts(l, "mod = ");
        options += starts(l, "option = ");
    }
    return lines <= most(b, "mods=", 8) && options <= most(b, "opciones=", 80);
}
// Lo elegido en el menú del juego: menu.txt, una línea «grupo:valor» por fila. El juego lo lee al abrirse.
std::string chosen(const std::string& game, const char* group) {
    Bytes b;
    core::read_file(game + "/menu.txt", b);
    const std::string s = "\n" + std::string(b.begin(), b.end()), key = std::string("\n") + group + ":";
    const size_t p = s.find(key);
    return p == std::string::npos ? "" : s.substr(p + key.size(), s.find_first_of("\r\n", p + key.size()) - p - key.size());
}
bool choose(const std::string& game, const std::string& group, const std::string& value) {
    Bytes b;
    core::read_file(game + "/menu.txt", b); // sin él, el juego arranca con lo de game.ini: con una línea basta
    std::string out;
    for (size_t p = 0; p < b.size();) {
        const size_t q = std::find(b.begin() + p, b.end(), '\n') - b.begin();
        std::string l(b.begin() + p, b.begin() + q);
        p = q + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (!l.empty() && !starts(l, (group + ":").c_str())) out += l + "\n";
    }
    out += group + ":" + value + "\n";
    return core::write_file(game + "/menu.txt", Bytes(out.begin(), out.end()));
}
bool write_card(const std::string& game, const Extra& x) {
    const std::string l = x.name + (x.extra ? "\nextra" : "") + (x.page ? "\npagina " + std::to_string(x.page) : "") + (x.extra && x.off ? "\napagado" : "");
    return core::write_file(game + "/mods/" + x.id + ".txt", Bytes(l.begin(), l.end()));
}
} // namespace

const Tree kTrees[] = {
#include "trees.inc"
};
const size_t kTreesCount = std::size(kTrees);

static std::vector<std::string> inside() {
    std::vector<std::string> v;
    const std::string x = title::reading().empty() ? "" : title::extra_root();
    if (!x.empty()) for (auto& n : all_packs()) if (n != "malon" && core::exists(x + "/mod." + n + ".pack")) v.push_back(n);
    return v;
}

static std::vector<std::string> names_in(const std::string& dir) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) if (e->d_name[0] != '.') v.push_back(e->d_name);
        closedir(d);
    }
    return v;
}
static bool trees_in(const std::string& romfs) {
    struct stat s;
    for (auto& t : kTrees) if (stat((romfs + "/Model/" + t.file).c_str(), &s) || (uint64_t)s.st_size != t.size) return false;
    return true;
}
static bool trees_in(const Done& p) {
    std::map<std::string, uint64_t> z;
    for (auto& e : p.e) z[e.name] = e.len;
    return std::all_of(std::begin(kTrees), std::end(kTrees), [&](const Tree& t) { auto i = z.find(std::string("Model/") + t.file); return i != z.end() && i->second == t.size; });
}
// ¿Ya los tiene? Un paquete de mods o un romfs suelto, en cualquier carpeta de juego de Ounce2NX, o dentro del NSP instalado.
static std::string trees_near(const std::string& game) {
    std::vector<std::string> packs, dirs;
    if (title::has_data(2)) if (const std::string x = title::extra_root(); !x.empty()) packs = {x + "/mod.arboles.pack", x + "/mod.suelo-5.pack"};
    const std::string root = std::string(core::kGames).substr(0, std::string(core::kGames).rfind('/'));
    for (auto& a : names_in(root)) for (auto& b : names_in(root + "/" + a)) {
        const std::string g = root + "/" + a + "/" + b;
        if (g != game) for (auto& n : names_in(g + "/mods")) if (ends(n, ".pack")) packs.push_back(g + "/mods/" + n);
        for (auto& n : names_in(g + "/updates")) dirs.push_back(g + "/updates/" + n + "/romfs");
        dirs.push_back(g + "/base/romfs");
        dirs.push_back(g + "/romfs");
    }
    for (auto& p : packs) { Done d; if (core::exists(p) && d.load(p) && trees_in(d)) return p; }
    for (auto& d : dirs) if (trees_in(d)) return d;
    return "";
}
static std::atomic<bool> trees_failed{false}; // ya se intentó y no salió: no insistir hasta abrir otra vez

unsigned have(const std::string& game) {
    unsigned h = 0;
    auto is = [&](const std::string& n) { return core::exists(pack_path(game, n)); };
    if (is("malon")) h |= Malon;
    if (is("personajes-alta")) h |= Hd;
    bool all = true;
    for (int i = 1; i <= kFloors; i++) all = all && is(floor_name(i));
    return all ? h | Floor : h;
}

std::vector<Extra> extras(const std::string& game) {
    std::vector<Extra> v;
    if (DIR* d = opendir((game + "/mods").c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            if (!ends(n, ".txt")) continue;
            Extra x;
            Bytes b;
            x.id = n.substr(0, n.size() - 4);
            struct stat st;
            if (x.id.empty() || x.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos ||
                stat(pack_path(game, x.id).c_str(), &st) || !core::read_file(game + "/mods/" + n, b)) continue;
            const auto end = std::find(b.begin(), b.end(), '\n');
            x.name = std::string(b.begin(), end);
            const std::string more(end, b.end()); // «extra» y «pagina 737634», cada uno en su línea
            x.extra = more.find("\nextra") != std::string::npos;
            x.off = more.find("\napagado") != std::string::npos;
            if (size_t p = more.find("\npagina "); p != std::string::npos) x.page = atoi(more.c_str() + p + 8);
            x.size = st.st_size;
            if (!x.name.empty()) v.push_back(x);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end(), [](const Extra& a, const Extra& b) { return a.id < b.id; });
    const std::string link = chosen(game, "mod"), all = chosen(game, "ext");
    for (auto& x : v) x.on = x.extra ? !x.off && all != "no" : x.id == link;
    return v;
}
std::vector<Extra> shelf(const std::string& game) {
    auto v = extras(game);
    const bool malon = have(game) & Malon;
    if (!malon && std::none_of(v.begin(), v.end(), [](const Extra& x) { return !x.extra; })) return v; // no hay a quién elegir
    Extra m, l;
    m.fixed = l.fixed = true;
    m.id = "malon";
    m.name = "Malon";
    m.on = malon && chosen(game, "mod") == m.id;
    l.id = "link";
    l.name = tr_ui("Link del juego", "The game’s Link");
    l.on = !m.on && std::none_of(v.begin(), v.end(), [](const Extra& x) { return !x.extra && x.on; });
    if (malon) v.insert(v.begin(), m);
    v.insert(v.begin(), l);
    return v;
}

bool ini_ok(const Bytes& b) {
    std::string s = "\n" + std::string(b.begin(), b.end());
    return s.find("\nmenu = ") != std::string::npos && s.find("\nlive = ") != std::string::npos;
}
Bytes ini(const Bytes& b, unsigned h, const std::vector<Extra>& own) {
    if (!ini_ok(b)) return b; // un NSP viejo no abre con líneas que no conoce
    std::vector<std::string> v, was, more[2]; // more: opciones y paquetes de Texturas que GonDog no pone
    std::string nl = "\n";
    for (size_t p = 0; p < b.size();) {
        size_t q = std::find(b.begin() + p, b.end(), '\n') - b.begin();
        std::string l(b.begin() + p, b.begin() + q);
        p = q + 1;
        if (!l.empty() && l.back() == '\r') { l.pop_back(); nl = "\r\n"; }
        if (!line_is_ours(l)) { v.push_back(l); continue; }
        was.push_back(l);
        const bool pack = starts(l, "mod = @tex:"), tex = pack || starts(l, "option = tex:");
        const std::string n = tex ? l.substr(l.find("tex:"), l.find(' ', l.find("tex:")) - l.find("tex:")) : "";
        if (tex && n != "tex:normal" && n != "tex:alta") more[pack].push_back(l);
    }
    std::vector<std::string> add;
    auto first_mod = [](std::vector<std::string>& l) { return std::find_if(l.begin(), l.end(), [](const std::string& x) { return starts(x, "mod = "); }); };
    const bool models = std::any_of(own.begin(), own.end(), [](const Extra& x) { return !x.extra; }), plus = std::any_of(own.begin(), own.end(), [](const Extra& x) { return x.extra && !x.off; });
    std::string menu = tr_ui("menu = Personaje", "menu = Character");
    if (h & Malon || models) { add.push_back(tr_ui("option = mod:link on Modelo: Link", "option = mod:link on Model: Link")); menu += " mod"; }
    if (h & Malon) add.push_back(tr_ui("option = mod:malon off Modelo: Malon", "option = mod:malon off Model: Malon"));
    for (auto& x : own) if (!x.extra) add.push_back("option = mod:" + x.id + tr_ui(" off Modelo: ", " off Model: ") + x.name);
    if (plus) { add.insert(add.end(), {tr_ui("option = ext:si on Extras: Sí", "option = ext:si on Extras: Yes"), "option = ext:no off Extras: No"}); menu += " ext"; }
    if (h & Hd) { add.insert(add.end(), {tr_ui("option = tex:normal on Texturas: Normal", "option = tex:normal on Textures: Normal"), tr_ui("option = tex:alta off Texturas: Alta", "option = tex:alta off Textures: High")}); add.insert(add.end(), more[0].begin(), more[0].end()); menu += " tex"; }
    if (h & Floor) {
        add.insert(add.end(), {tr_ui("option = sue:normal on Suelo: Normal", "option = sue:normal on Ground detail: Normal"), tr_ui("option = sue:nitido off Suelo: Nítido", "option = sue:nitido off Ground detail: Enhanced")});
        for (int i = 1; i <= kFloors; i++) add.push_back("mod = @sue:nitido " + floor_name(i));
        menu += " sue";
    }
    std::vector<Extra> big; // si dos cambian lo mismo, gana el más chico: suele ser el que se eligió por eso
    for (auto& x : own) if (x.extra && !x.off) big.push_back(x);
    std::stable_sort(big.begin(), big.end(), [](const Extra& a, const Extra& b) { return a.size > b.size; });
    for (auto& x : big) add.insert(first_mod(add), "mod = @ext:si " + x.id);
    for (auto& x : own) if (!x.extra) add.insert(first_mod(add), "mod = @mod:" + x.id + " " + x.id); // el que va antes gana
    if (h & Malon) add.push_back("mod = @mod:malon malon");
    if (h & Hd) { add.push_back("mod = @tex:alta personajes-alta"); add.insert(add.end(), more[1].begin(), more[1].end()); }
    if (h || !own.empty()) {
        // Con las mismas líneas en otro orden (un game.ini hecho a mano) no hay nada que cambiar.
        std::vector<std::string> now = add;
        now.push_back(menu);
        // Ni aunque estén en el otro idioma: cambiar el de GonDog no es algo que falte preparar.
        for (auto* l : {&now, &was}) {
            for (auto& x : *l)
                for (auto& [es, en] : {std::pair{"menu = Personaje", "menu = Character"}, {" Modelo: ", " Model: "}, {" Extras: Sí", " Extras: Yes"}, {" Texturas: Alta", " Textures: High"}, {" Texturas: ", " Textures: "}, {" Suelo: Nítido", " Ground detail: Enhanced"}, {" Suelo: ", " Ground detail: "}})
                    if (size_t at = x.find(es); at != std::string::npos) { x.replace(at, strlen(es), en); break; }
            std::sort(l->begin(), l->end());
        }
        if (now == was) return b;
        auto is_menu = [](const std::string& l) { return starts(l, "menu = "); };
        auto last = std::find_if(v.rbegin(), v.rend(), is_menu).base();
        v.insert(last, menu);
        // Antes de cualquier otro paquete: el NSP usa la tabla de tamaños del primero que esté encendido.
        v.insert(std::find_if(v.begin(), v.end(), [&](const std::string& l) { return is_menu(l) || starts(l, "mod = "); }), add.begin(), add.end());
    }
    std::string s;
    for (auto& l : v) s += l + nl;
    return Bytes(s.begin(), s.end());
}

Info check(const std::string& game, diet::State d) {
    Info r;
    if (game.empty()) return r;
    r.image = d != diet::Unknown && d != diet::NoImage && d != diet::Halfway && d != diet::Mixed;
    Bytes b;
    r.version = core::read_file(game + "/game.ini", b) && ini_ok(b);
    static const char kZone[] = "\nzone = "; // las zonas de Aventura: nacieron con la 202
    r.shaders = r.version && std::search(b.begin(), b.end(), kZone, kZone + sizeof(kZone) - 1) != b.end();
    r.have = have(game);
    r.inside = inside().size() == all_packs().size() - 1;
    r.keys = keyed(game);
    r.originals = d == diet::Ready && !core::exists(game + "/texture-diet.list");
    r.listed = ini(b, r.have, extras(game)) == b;
    const auto mine = extras(game);
    const bool trees = core::exists(pack_path(game, "arboles")) || std::any_of(mine.begin(), mine.end(), [](const Extra& x) { return x.page == kTreesPage; });
    if ((r.have || !mine.empty() || !trees) && r.image) try {
            Game g(diet::open_image(game));
            if (!trees) for (auto& t : kTrees) { auto i = g.f.find(std::string("Model/") + t.file); r.trees = r.trees || (i != g.f.end() && i->second.size < t.size); }
            r.trees_here = r.trees && !trees_failed && !trees_near(game).empty();
            Bytes t = g.packed(g.table);
            for (auto& n : packs_of(game)) {
                Done p;
                if (core::exists(pack_path(game, n)) && (r.have & Floor || !starts(n, "suelo")) && (!p.load(pack_path(game, n)) || !matches(p, t))) r.fresh = false;
            }
        } catch (const std::exception&) { r.fresh = false; }
    return r;
}

std::string reseal(const std::string& game) {
    if (!have(game) && extras(game).empty()) return "";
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
        // Los que trae el NSP de una versión anterior: el programa nuevo no los toma de ahí. Van antes que Malon: seal() junta después las tablas.
        uint64_t size = 0;
        std::vector<std::string> bring;
        for (auto& n : inside()) {
            Done p;
            uint64_t z = 0;
            if (!core::exists(pack_path(game, n)) && p.load(title::extra_root() + "/mod." + n + ".pack", &z)) { bring.push_back(n); size += z; }
        }
        if (size && free_space(game) < size + need)
            fail(tr_ui("Hacen falta ", "You need ") + std::to_string((size + need) >> 20) + tr_ui(" MB libres en la SD.", " MB of free space on the SD card."));
        total = size;
        for (auto& n : bring) {
            const std::string to = pack_path(game, n), tmp = to + ".tmp";
            std::unique_ptr<FILE, int (*)(FILE*)> a(fopen((title::extra_root() + "/mod." + n + ".pack").c_str(), "rb"), fclose), b(fopen(tmp.c_str(), "wb"), fclose);
            Bytes z(4u << 20);
            bool ok = a && b;
            for (size_t k; ok && (k = fread(z.data(), 1, z.size(), a.get()));) {
                ok = fwrite(z.data(), 1, k, b.get()) == k;
                done += k;
                if (stop) { b.reset(); unlink(tmp.c_str()); throw Stopped(); }
            }
            ok = ok && !ferror(a.get()) && !fclose(b.release());
            Done p;
            if (!ok || !p.load(tmp) || rename(tmp.c_str(), to.c_str())) { b.reset(); unlink(tmp.c_str()); fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available.")); }
        }
        done = total = 0;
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
        core::trace("adicionales: ultimos ajustes");
        seal(game, g, j.known);
        core::trace("adicionales: listos");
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

// ── shaders.prekey (o2n/nvn_pack.h O2nPrekey*), portado de tools/shaders/o2n_shprekey.py ──
// Los archivos de Shader/ traen sus shaders en BNSH: fichas delante y, detrás, una zona de memoria con el código. Para
// cada zona se anota dónde está cada shader y su nombre, SHA-256 de ficha y código. El mayor ocupa 320 MB
// descomprimido: se lee dos veces por partes, primero para saber dónde empieza cada zona y luego para sacar lo suyo.
namespace {
constexpr uint32_t kCtl = 0x48, kPrint = 0x1000;
constexpr char kKeys[] = "/shaders.prekey", kKeysMagic[] = "O2NPREK1";
using Head = std::array<uint8_t, kCtl>;
using Shaders = std::map<std::tuple<uint64_t, uint32_t, Head>, std::pair<uint64_t, uint32_t>>; // (sitio, largo, ficha) -> (nombre, constantes)
using Zone = std::array<uint64_t, 4>; // tamaño, última página, y la huella de la primera y la última
struct Zones { std::map<Zone, Shaders> good; std::set<Zone> twice; }; // twice: misma huella con otros shaders, no valen

// Un archivo del juego descomprimido por trozos. got(trozo) -> false para dejar de leer.
void stream(const Game& g, const std::string& key, const std::function<void(uint64_t)>& tick, const std::function<bool(const uint8_t*, size_t)>& got) {
    const auto& e = g.f.at(key);
    Bytes in, out(1u << 20);
    bool first = true, more = true;
    size_t left = 1;
    for (uint64_t at = 0; at < e.size && more;) {
        const uint64_t n = std::min<uint64_t>(1u << 20, e.size - at);
        in = g.raw(e.off + at, n);
        at += n;
        if (first) {
            if (n < 8 || rd<uint32_t>(&in[0]) != 0xFD2FB528) fail(tr_ui("Un archivo del juego no se entiende.", "GonDog doesn’t recognize this file format."));
            ZSTD_DCtx_reset(g.dc, ZSTD_reset_session_and_parameters);
            auto d = g.dict(ZSTD_getDictID_fromFrame(in.data(), in.size()));
            if (d.first) ZSTD_DCtx_loadDictionary(g.dc, d.first, d.second);
            first = false;
        }
        ZSTD_inBuffer i = {in.data(), in.size(), 0};
        for (bool full = false; more && (i.pos < i.size || full);) {
            ZSTD_outBuffer o = {out.data(), out.size(), 0};
            left = ZSTD_decompressStream(g.dc, &o, &i);
            if (ZSTD_isError(left)) fail(tr_ui("Un archivo del juego está dañado. Copia otra vez desde tu PC los cinco de romfs.o2n-image: 0, 1, 2, 3 y 4.", "A game file is damaged. Restore all five original files (0 through 4) in romfs.o2n-image from your computer."));
            full = o.pos == o.size;
            more = !o.pos || got(out.data(), o.pos);
            if (!left) break;
        }
        tick(n);
        if (!left) break;
    }
    ZSTD_DCtx_reset(g.dc, ZSTD_reset_session_and_parameters);
    if (more && left) fail(tr_ui("La copia del juego está incompleta.", "Some game files are missing or incomplete."));
}
// Lo que se va leyendo, desde donde todavía haga falta.
struct Rolling {
    Bytes b;
    uint64_t at = 0; // dónde está b[0] en el archivo
    uint64_t end() const { return at + b.size(); }
    void add(const uint8_t* p, size_t n) { b.insert(b.end(), p, p + n); }
    void drop(uint64_t to) { // lo de antes de «to» ya no sirve
        if (to <= at) return;
        if (to >= end()) { at = end(); b.clear(); return; } // lo que falte hasta «to» se tira al llegar
        b.erase(b.begin(), b.begin() + (to - at));
        at = to;
    }
    const uint8_t* of(uint64_t a) const { return &b[a - at]; }
};
struct Bnsh { uint64_t base, rlt, lo = 0, size = 0; };
std::vector<Bnsh> find_zones(const Game& g, const std::string& key, const std::function<void(uint64_t)>& tick) {
    std::vector<Bnsh> v, ok;
    Rolling r;
    uint64_t seen = 0; // hasta dónde se buscó
    size_t left = 0;   // desde cuál falta la tabla
    stream(g, key, tick, [&](const uint8_t* p, size_t n) {
        r.add(p, n);
        static const uint8_t magic[9] = "BNSH\0\0\0";
        while (seen + 0x88 <= r.end()) {
            const uint8_t *from = r.of(seen), *last = r.b.data() + r.b.size() - 0x88 + 8, *x = std::search(from, last, magic, magic + 8);
            if (x == last) { seen = r.end() - 0x88 + 1; break; }
            const uint64_t base = r.at + (x - r.b.data());
            if (!memcmp(x + 0x60, "grsc", 4)) v.push_back({base, base + rd<uint32_t>(x + 0x18)});
            seen = base + 8;
        }
        uint64_t keep = seen;
        for (size_t i = left; i < v.size(); i++) { // las tablas van detrás de su zona, así que llegan en orden
            if (v[i].rlt < r.at || v[i].rlt + 0x88 > r.end()) { if (v[i].rlt >= r.at) keep = std::min(keep, v[i].rlt); continue; }
            const uint8_t* t = r.of(v[i].rlt);
            const uint32_t pos = rd<uint32_t>(t + 0x10 + 0x18 * 4 + 8), size = rd<uint32_t>(t + 0x10 + 0x18 * 4 + 12);
            if (!memcmp(t, "_RLT", 4) && rd<uint32_t>(t + 8) > 4 && size && !(pos & 0xFFF) && !(size & 0xFFF)) { v[i].lo = v[i].base + pos; v[i].size = size; }
            v[i].rlt = 0;
        }
        while (left < v.size() && !v[left].rlt) left++;
        r.drop(keep);
        return true;
    });
    for (auto& b : v) if (b.size && b.lo + b.size <= r.end()) ok.push_back(b);
    return ok;
}
// Las fichas de un BNSH: m, sus bytes desde el principio hasta la zona.
std::map<std::pair<uint64_t, uint32_t>, std::set<Head>> heads(const Bytes& m, const Bnsh& z) {
    std::map<std::pair<uint64_t, uint32_t>, std::set<Head>> out;
    auto q = [&](uint64_t a) { return a <= m.size() && m.size() - a >= 8 ? rd<uint64_t>(&m[a]) : 0; };
    const uint64_t lo = z.lo - z.base;
    if (m.size() < 0x88) return out;
    const uint32_t n = rd<uint32_t>(&m[0x7C]);
    const uint64_t table = rd<uint64_t>(&m[0x80]);
    if (n > 1u << 20) return out;
    for (uint32_t v = 0; v < n; v++) {
        const uint64_t prog = q(table + 0x40ull * v + 0x10);
        for (int s = 0; prog && s < 6; s++) {
            const uint64_t sc = q(prog + 8 + 8 * s);
            if (!sc || sc > m.size() || m.size() - sc < 0x20) continue;
            const uint64_t ctl = rd<uint64_t>(&m[sc + 8]), code = rd<uint64_t>(&m[sc + 16]);
            const uint32_t len = rd<uint32_t>(&m[sc + 24]), nctl = rd<uint32_t>(&m[sc + 28]);
            if (ctl > m.size() || m.size() - ctl < kCtl || nctl < kCtl) continue;
            Head h;
            memcpy(h.data(), &m[ctl], kCtl);
            if (rd<uint32_t>(&h[0]) != 0x98761234 || rd<uint32_t>(&h[4]) != 0xC9 || rd<uint32_t>(&h[0x44]) != len || !len || len >= 1u << 24) continue;
            if (code < lo || code + len > lo + z.size || (code - lo) % 0x100) continue;
            memset(&h[0x30], 0, 4);
            out[{code - lo, len}].insert(h);
        }
    }
    return out;
}
void read_zones(const Game& g, const std::string& key, const std::vector<Bnsh>& v, Zones& zones, const std::function<void(uint64_t)>& tick) {
    Rolling r;
    size_t k = 0;
    bool inside = false;
    std::map<std::pair<uint64_t, uint32_t>, std::set<Head>> of;
    struct Need { uint64_t at; uint32_t len; int what; }; // what: 0 y 1, las huellas; 2, un shader
    std::vector<Need> need;
    size_t next = 0;
    Zone zone = {};
    Shaders got;
    Bytes b;
    stream(g, key, tick, [&](const uint8_t* p, size_t n) {
        r.add(p, n);
        while (k < v.size()) {
            const Bnsh& z = v[k];
            if (!inside) {
                r.drop(z.base);
                if (r.at != z.base || r.end() < z.lo) break;
                of = heads(Bytes(r.of(z.base), r.of(z.base) + (z.lo - z.base)), z);
                need.clear();
                got.clear();
                next = 0;
                uint64_t top = 0;
                for (auto& [s, h] : of) { need.push_back({z.lo + s.first, s.second, 2}); top = std::max(top, s.first + s.second); }
                if (top) {
                    zone = {z.size, (top - 1) & ~(uint64_t)(kPrint - 1), 0, 0};
                    need.push_back({z.lo, kPrint, 0});
                    need.push_back({z.lo + zone[1], kPrint, 1});
                }
                std::stable_sort(need.begin(), need.end(), [](const Need& x, const Need& y) { return x.at < y.at; });
                inside = true;
            }
            while (next < need.size()) {
                const Need& x = need[next];
                r.drop(x.at);
                if (r.at != x.at || r.end() < x.at + x.len) break;
                const uint8_t* d = r.of(x.at);
                if (x.what < 2) zone[2 + x.what] = fnv(d, kPrint);
                else {
                    b.resize(kCtl + x.len);
                    memcpy(&b[kCtl], d, x.len);
                    for (auto& h : of[{x.at - z.lo, x.len}]) {
                        memcpy(&b[0], h.data(), kCtl);
                        uint8_t sha[32];
                        title::sha256(b.data(), b.size(), sha);
                        uint64_t name = 0;
                        for (int i = 0; i < 8; i++) name = name << 8 | sha[i];
                        got[{x.at - z.lo, x.len, h}] = {name, std::min(rd<uint32_t>(&h[0x40]), x.len)};
                    }
                }
                next++;
            }
            if (next < need.size()) break;
            if (!got.empty()) {
                auto it = zones.good.find(zone);
                if (it == zones.good.end()) zones.good[zone] = std::move(got);
                else if (it->second != got) zones.twice.insert(zone);
            }
            inside = false;
            k++;
        }
        return k < v.size();
    });
}
} // namespace

bool keyed(const std::string& game) {
    cable::need(game + kKeys);
    FILE* f = fopen((game + kKeys).c_str(), "rb");
    if (!f) return false;
    uint8_t h[16];
    const bool ok = fread(h, 1, 16, f) == 16 && !memcmp(h, kKeysMagic, 8) && !fseeko(f, 0, SEEK_END) &&
                    (uint64_t)ftello(f) == 16 + 40ull * rd<uint32_t>(h + 8) + 32ull * rd<uint32_t>(h + 12) && rd<uint32_t>(h + 12);
    fclose(f);
    return ok;
}

std::string key_shaders(const std::string& game, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop) {
    if (title::running() == title::Game) return tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first.");
    std::string err;
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    try {
        Game g(diet::open_image(game));
        std::vector<std::string> names;
        uint64_t all = 0;
        for (auto& [p, e] : g.f) if (starts(p, "Shader/")) { names.push_back(p); all += 2 * e.size; }
        total = all;
        auto tick = [&](uint64_t n) { done += n; if (stop) throw Stopped(); };
        Zones z;
        for (auto& n : names) {
            auto v = find_zones(g, n, tick);
            const uint64_t was = done;
            read_zones(g, n, v, z, tick);
            done = was + g.f.at(n).size; // pudo acabar antes
        }
        Bytes head, rows;
        uint32_t count = 0, kept = 0;
        for (auto& [id, s] : z.good) {
            if (z.twice.count(id)) continue;
            uint8_t w[40];
            memcpy(w, id.data(), 32);
            wr<uint32_t>(w + 32, count);
            wr<uint32_t>(w + 36, s.size());
            head.insert(head.end(), w, w + 40);
            for (auto& [at, x] : s) {
                uint8_t e[32] = {};
                wr<uint64_t>(e, x.first);
                wr<uint64_t>(e + 8, fnv(std::get<2>(at).data(), kCtl));
                wr<uint32_t>(e + 16, std::get<0>(at));
                wr<uint32_t>(e + 20, std::get<1>(at));
                wr<uint32_t>(e + 24, x.second);
                rows.insert(rows.end(), e, e + 32);
            }
            count += s.size();
            kept++;
        }
        if (!count) fail(tr_ui("No encontré los shaders en tu copia del juego.", "GonDog couldn’t find the shaders in your copy of the game."));
        Bytes out(16);
        memcpy(&out[0], kKeysMagic, 8);
        wr<uint32_t>(&out[8], kept);
        wr<uint32_t>(&out[12], count);
        out.insert(out.end(), head.begin(), head.end());
        out.insert(out.end(), rows.begin(), rows.end());
        core::trace(("shaders.prekey: " + std::to_string(kept) + " zonas, " + std::to_string(count) + " shaders").c_str());
        if (!core::write_file(game + kKeys, out)) fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available."));
    } catch (const Stopped&) {
    } catch (const std::bad_alloc&) {
        err = tr_ui("Falta memoria. Abre GonDog manteniendo R al abrir un juego.", "Not enough memory. Hold R while starting a game, then select GonDog from the Homebrew Menu.");
    } catch (const std::exception& e) {
        err = e.what();
    }
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return err;
}

#if !defined(GONDOG_PC) || defined(GD_PC) // el programa de PC no los recibe
namespace {
// Lo que el mod trae descomprimido, aunque lo hayan hecho con otra herramienta.
Bytes opened(const Game& g, const Bytes& z) {
    if (z.size() < 8) fail(tr_ui("Ese mod trae un archivo vacío.", "This mod has an empty file."));
    if (rd<uint32_t>(&z[0]) != 0xFD2FB528) return z; // sin comprimir
    const unsigned long long n = ZSTD_getFrameContentSize(z.data(), z.size());
    if (n != ZSTD_CONTENTSIZE_UNKNOWN) return g.plain(z);
    ZSTD_DCtx_reset(g.dc, ZSTD_reset_session_and_parameters);
    auto d = g.dict(ZSTD_getDictID_fromFrame(z.data(), z.size()));
    if (d.first) ZSTD_DCtx_loadDictionary(g.dc, d.first, d.second);
    Bytes b;
    ZSTD_inBuffer in = {z.data(), z.size(), 0};
    for (size_t left = 1; left;) {
        const size_t at = b.size();
        if (at > (64u << 20)) fail(tr_ui("Ese mod pesa demasiado para esta consola.", "This mod is too large for this console."));
        b.resize(at + (1u << 20));
        ZSTD_outBuffer out = {&b[at], 1u << 20, 0};
        left = ZSTD_decompressStream(g.dc, &out, &in);
        if (ZSTD_isError(left) || (left && !out.pos && in.pos == in.size)) fail(tr_ui("Ese mod trae un archivo dañado. Descárgalo otra vez.", "This mod has a damaged file. Download it again."));
        b.resize(at + out.pos);
    }
    ZSTD_DCtx_reset(g.dc, ZSTD_reset_session_and_parameters);
    return b;
}
struct Archive {
    archive* a = archive_read_new();
    archive_entry* e = nullptr;
    explicit Archive(const std::string& path) {
        archive_read_support_filter_all(a);
        archive_read_support_format_zip(a);
        archive_read_support_format_rar(a);
        archive_read_support_format_rar5(a);
        archive_read_support_format_7zip(a);
        check(archive_read_open_filename(a, path.c_str(), 256 << 10));
    }
    ~Archive() { archive_read_free(a); }
    void check(int rc) {
        if (rc == ARCHIVE_OK || rc == ARCHIVE_WARN) return;
        core::trace((std::string("mod: ") + (archive_error_string(a) ? archive_error_string(a) : "?")).c_str());
        if (archive_errno(a) == ENOMEM) throw std::bad_alloc();
        fail(tr_ui("Ese archivo está incompleto, dañado o tiene contraseña. Descárgalo otra vez.", "That file is incomplete, damaged or password-protected. Download it again."));
    }
    bool next() {
        for (;;) {
            const int rc = archive_read_next_header(a, &e);
            if (rc == ARCHIVE_EOF) return false;
            check(rc);
            if (archive_entry_filetype(e) == AE_IFREG && name().size()) return true;
        }
    }
    std::string name() const {
        const char* n = archive_entry_pathname_utf8(e);
        if (!n) n = archive_entry_pathname(e);
        std::string s = n ? n : "";
        for (char& c : s) if (c == '\\') c = '/';
        return s;
    }
    Bytes data() {
        Bytes b;
        for (;;) {
            const size_t at = b.size();
            if (at > (64u << 20)) fail(tr_ui("Ese mod pesa demasiado para esta consola.", "This mod is too large for this console."));
            b.resize(at + (256 << 10));
            const la_ssize_t n = archive_read_data(a, &b[at], 256 << 10);
            if (n < 0) check((int)n);
            b.resize(at + std::max<la_ssize_t>(n, 0));
            if (n <= 0) return b;
        }
    }
};
std::string id_for(const std::string& game, const std::string& name) {
    std::string s, plain = name;
    for (const char* p : {"áa", "ée", "íi", "óo", "úu", "ñn", "Áa", "Ée", "Íi", "Óo", "Úu", "Ñn"}) // «Árboles» → arboles, no rboles
        for (size_t at; (at = plain.find(p, 0, 2)) != std::string::npos;) plain.replace(at, 2, 1, p[2]);
    for (unsigned char c : plain) if (isalnum(c) && c < 128 && s.size() < 10) s += (char)tolower(c);
    if (s.empty()) s = "mod";
    const auto had = extras(game);
    auto taken = [&](const std::string& x) {
        const auto base = all_packs();
        return x == "link" || core::exists(pack_path(game, x)) || std::find(base.begin(), base.end(), x) != base.end() || std::any_of(had.begin(), had.end(), [&](const Extra& e) { return e.id == x; });
    };
    std::string t = s;
    for (int i = 2; taken(t); i++) t = s.substr(0, 9) + std::to_string(i);
    return t;
}
const char* too_many() { return tr_ui("Ya tienes puestos todos los mods que el juego acepta. Apaga o quita uno y prueba otra vez.", "The game already has as many mods as it accepts. Turn one off or remove it and try again."); }
// Cómo se leerá en el menú del juego.
std::string label(const std::string& name) {
    std::string s;
    for (char c : name) s += strchr("#;@=:|_", c) ? ' ' : c;
    while (!s.empty() && s[0] == ' ') s.erase(0, 1);
    size_t n = 0, chars = 0;
    for (; n < s.size() && chars < 18; n++) chars += n + 1 == s.size() || ((unsigned char)s[n + 1] & 0xC0) != 0x80;
    s.resize(n);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s.empty() ? "Mod" : s;
}
} // namespace

Added add(const std::string& game, const std::string& file, const std::string& name, std::atomic<uint64_t>& done, const std::atomic<bool>& stop, Kind kind, int page) {
    Added r;
    if (title::running() == title::Game) { r.err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return r; }
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    std::string id;
    try {
        Bytes now;
        if (!core::read_file(game + "/game.ini", now) || !ini_ok(now)) fail(tr_ui("Instala antes la Prueba 130 o una más nueva.", "Install Build 130 or later to use mods."));
        id = id_for(game, name);
        auto all = extras(game);
        all.push_back({id, label(name), 0, kind == Kind::Extra});
        if (!fits(ini(now, have(game), all))) fail(too_many());
        if (free_space(game) < 120ull << 20) fail(tr_ui("Hacen falta 120 MB libres en la SD.", "You need 120 MB of free space on the SD card."));
        core::make_dirs(game + "/mods");
        Game g(diet::open_image(game));
        Known known;
        uint64_t grows = 0;
        bool code = false, bare = false, body = false; // body: cambia a Link o su ropa
        {
            Archive a(file);
            Pack p(game, id);
            while (a.next()) {
                if (stop) throw Stopped();
                // Solo se usa el nombre del archivo y su carpeta, y solo si el juego ya tiene uno igual.
                std::string n = a.name(), low = n;
                for (char& c : low) c = tolower((unsigned char)c);
                code = code || low.find("exefs") != std::string::npos || ends(low, ".ips") || ends(low, ".pchtxt");
                const size_t s = n.rfind('/'), u = s == std::string::npos || !s ? std::string::npos : n.rfind('/', s - 1);
                std::string key = s == std::string::npos ? "" : n.substr(u == std::string::npos ? 0 : u + 1);
                if (ends(key, ".bfres") || ends(key, ".bntx")) key += ".zs";
                // Los dibujos del menú y sus sombras.
                for (const std::string dir : {"UI/Tex/Icon", "UI/Tex/IconSh"}) {
                    const std::string up = s == std::string::npos ? "" : n.substr(0, s);
                    if (up == dir || ends(up, ("/" + dir).c_str())) key = "UI/Tex/" + key;
                }
                const bool icon = starts(key, "UI/Tex/"), mesh = starts(key, "Model/") && ends(key, ".bfres.zs"), tex = (icon || starts(key, "Tex/")) && ends(key, ".bntx.zs");
                if ((!mesh && !tex) || !g.f.count(key)) {
                    r.left += low.find("romfs/") != std::string::npos && low.find("resourcesizetable") == std::string::npos && ends(low, ".zs");
                    continue;
                }
                if (known.count(key)) continue; // trae varias versiones: la primera
                const Bytes old = g.packed(key);
                Bytes raw = a.data(), b = opened(g, raw);
                const uint64_t was = g.plain_size(key);
                if (page == kTreesPage) { // del propio juego: van tal cual
                    if (!mesh || b.size() < 0x100 || memcmp(&b[0], "FRES", 4)) continue;
                    p.add(key, raw);
                    known[key] = {b.size(), was};
                    done = ++r.files;
                    continue;
                }
                if (tex) {
                    if (b.size() < 0x1000 || memcmp(&b[0], "BNTX", 4)) fail(tr_ui("Ese mod trae una textura que no se entiende.", "This mod has a texture GonDog doesn’t recognize."));
                    if (!icon) {
                        const int64_t m = o2n_diet_bntx_cap(b.data(), b.size(), key.find("_Alb") != std::string::npos ? 512 : 384);
                        if (m > 0) b.resize(m);
                        if (each_texture(b, 5, false)) each_texture(b, 5, true);
                    }
                } else if (ends(key, ".anim.bfres.zs")) {
                    if (b.size() < 0x100 || memcmp(&b[0], "FRES", 4)) fail(tr_ui("Ese mod trae un modelo que no se entiende.", "This mod has a model GonDog doesn’t recognize."));
                } else {
                    b = fres::weights(b, g.plain(old));
                    if (fres::inside(b)) core::trace(("mod: triángulos fuera de " + key).c_str());
                    if (key == model(kLink[0]) + ".zs") bare = fres::keep_dressed(b);
                }
                grows += b.size() > was ? b.size() - was : 0;
                if (b.size() > (24u << 20) || grows > (48u << 20)) fail(tr_ui("Ese mod pesa demasiado para esta consola.", "This mod is too large for this console."));
                p.add(key, g.pack_like(old, b, 9));
                known[key] = {b.size(), was};
                if (!icon) {
                    body = body || starts(key, "Model/Player_") || (!mesh && key.find("_Player_") != std::string::npos);
                    for (const char* suit : kSuits) body = body || key.find(suit) != std::string::npos;
                }
                done = ++r.files;
            }
            if (!r.files) fail(code ? tr_ui("Ese mod cambia cómo se juega, y esos no sirven aquí. Van bien los de personajes, ropa, espadas o escudos.", "This mod changes how the game plays, and those don’t work here. Character, clothes, sword and shield mods do.")
                                    : tr_ui("Ahí no hay nada que se pueda usar: GonDog busca las carpetas Model y Tex.", "There is nothing to use there: GonDog looks for the Model and Tex folders."));
            // Cuerpo de una sola pieza: la túnica del juego se vería encima, sin cabeza dentro.
            for (const char* suit : kSuits) {
                const std::string to = model(suit) + ".zs";
                if (!bare || known.count(to)) continue;
                const Bytes old = g.packed(to);
                p.add(to, g.pack_like(old, fres::hide(g.plain(old)), 9));
            }
            p.close(g.table);
        }
        // Una versión que no dice sus topes tiene el menú lleno: no le cabe la fila de Extras.
        r.extra = (kind == Kind::Extra || (kind == Kind::Any && !body)) && most(now, "mods=", 8) > 8;
        if (!write_card(game, {id, label(name), 0, r.extra, page})) fail(tr_ui("No se pudo escribir en la SD. ¿Está llena?", "Could not write to the SD card. Check how much space is available."));
        seal(game, g, known);
        if (const std::string e = use(game, id, true); !e.empty()) fail(e); // se agregó para usarlo
        r.id = id;
    } catch (const Stopped&) {
        r.err = tr_ui("Cancelado.", "Canceled.");
    } catch (const std::bad_alloc&) {
        r.err = tr_ui("Falta memoria. Abre GonDog manteniendo R al abrir un juego.", "Not enough memory. Hold R while starting a game, then select GonDog from the Homebrew Menu.");
    } catch (const std::exception& e) {
        r.err = e.what();
    }
    if (!r.err.empty() && !id.empty()) remove(game, id);
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return r;
}
#endif
bool remove(const std::string& game, const std::string& id) {
    if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos) return false;
    unlink((game + "/mods/" + id + ".txt").c_str()); // primero el nombre: sin él ya no cuenta
    unlink(pack_path(game, id).c_str());
    return core::update_ini(game) && (chosen(game, "mod") != id || choose(game, "mod", "link"));
}
#if !defined(GONDOG_PC) || defined(GD_PC)
std::string use(const std::string& game, const std::string& id, bool on) {
    if (title::running() == title::Game) return tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); // al cerrarse escribe lo suyo
    const char* unsaved = tr_ui("No se pudieron escribir los ajustes.", "Could not save your settings.");
    auto v = extras(game);
    const auto x = std::find_if(v.begin(), v.end(), [&](const Extra& e) { return e.id == id; });
    if (x == v.end() || !x->extra) {
        if (x == v.end() && id != "link" && !(id == "malon" && have(game) & Malon)) return unsaved;
        return core::update_ini(game) && choose(game, "mod", on ? id : "link") ? "" : unsaved;
    }
    // Con «Extras: No» en el juego no se ve ninguno: al poner uno aquí, los demás quedan apagados, como se veían.
    std::vector<Extra> changed;
    for (auto& e : v) {
        if (!e.extra) continue;
        const bool off = e.id == id ? !on : !e.on;
        if (off != e.off) { e.off = off; changed.push_back(e); }
    }
    Bytes now;
    if (!core::read_file(game + "/game.ini", now)) return unsaved;
    if (on && !fits(ini(now, have(game), v))) return too_many();
    for (auto& e : changed) if (!write_card(game, e)) return unsaved;
    return core::update_ini(game) && choose(game, "ext", "si") ? "" : unsaved;
}
#endif

Added add_trees(const std::string& game, const std::string& name, const std::atomic<bool>& stop, const std::string& dir) {
    Added r;
    const std::string from = dir.empty() ? trees_near(game) : dir, zip = std::string(core::kData) + "/arboles.zip";
    Done p;
    const bool pack = ends(from, ".pack");
    core::make_dirs(core::kData);
    std::unique_ptr<FILE, int (*)(FILE*)> f(pack && p.load(from) ? fopen(from.c_str(), "rb") : nullptr, [](FILE* x) { return x ? fclose(x) : 0; });
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_zip_set_compression_store(a);
    bool ok = !from.empty() && archive_write_open_filename(a, zip.c_str()) == ARCHIVE_OK;
    for (auto& t : kTrees) {
        if (!ok) break;
        Bytes b;
        if (pack) {
            for (auto& e : p.e) if (e.name == std::string("Model/") + t.file) { b.resize(e.len); ok = f && !fseeko(f.get(), e.at, SEEK_SET) && fread(b.data(), 1, b.size(), f.get()) == b.size(); }
        } else ok = core::read_file(from + "/Model/" + t.file, b);
        ok = ok && b.size() == t.size;
        if (!ok) break;
        archive_entry* e = archive_entry_new();
        archive_entry_set_pathname(e, (std::string("romfs/Model/") + t.file).c_str());
        archive_entry_set_size(e, b.size());
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0644);
        ok = archive_write_header(a, e) == ARCHIVE_OK && archive_write_data(a, b.data(), b.size()) == (la_ssize_t)b.size();
        archive_entry_free(e);
    }
    ok = archive_write_close(a) == ARCHIVE_OK && ok;
    archive_write_free(a);
    std::atomic<uint64_t> n{0};
    if (ok) r = add(game, zip, name, n, stop, Kind::Extra, kTreesPage);
    else r.err = tr_ui("No se pudieron leer los árboles.", "Could not read the trees.");
    unlink(zip.c_str());
    if (!r.err.empty() && !stop) trees_failed = true;
    core::trace(("arboles: " + from + (r.err.empty() ? "" : " " + r.err)).c_str());
    return r;
}
} // namespace mods
