#include "language.hpp"
// Compresión de texturas dentro de la imagen del juego (partes 0..63 de romfs.o2n-image).
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zstd.h>

#include <fcntl.h>

#include <algorithm>
#include <map>
#include <mutex>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef __SWITCH__
#include <switch.h>
#else
#include <fcntl.h>
#include <unistd.h>
#ifndef O_BINARY
#define O_BINARY 0
#endif
#endif

#include "core.hpp"
#include "cable.hpp"
extern "C" {
#include "o2n/texdiet.h"
}

namespace diet {
namespace {
bool is_dir(const std::string& p) {
    struct stat st;
    return !stat(p.c_str(), &st) && S_ISDIR(st.st_mode);
}
// La misma carpeta que elige el NSP: la actualización más alta, luego base, luego el juego.
} // namespace
std::string image_dir(const std::string& game) {
    std::string best;
    uint64_t ver = 0;
    auto has = [](const std::string& p) { return is_dir(p) || is_dir(p + ".o2n-pack") || is_dir(p + ".o2n-image"); };
    if (DIR* d = opendir((game + "/updates").c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name, p = game + "/updates/" + n + "/romfs";
            if (n.empty() || n.size() > 10 || n.find_first_not_of("0123456789") != std::string::npos || !has(p)) continue;
            uint64_t v = strtoull(n.c_str(), nullptr, 10);
            if (best.empty() || v > ver) { best = p; ver = v; }
        }
        closedir(d);
    }
    if (best.empty() && has(game + "/base/romfs")) best = game + "/base/romfs";
    if (best.empty() && has(game + "/romfs")) best = game + "/romfs";
    return !best.empty() && is_dir(best + ".o2n-image") ? best + ".o2n-image" : "";
}
namespace {
uint32_t texture_size(const std::string& game) {
    core::Bytes b;
    if (!core::read_file(game + "/settings.ini", b)) return 0;
    std::string s = "\n" + std::string(b.begin(), b.end());
    size_t p = s.find("\ntexture_size");
    if (p == std::string::npos || (p = s.find('=', p)) == std::string::npos) return 0;
    return strtoul(s.c_str() + p + 1, nullptr, 10);
}

const std::string kMark = std::string(core::kData) + "/texturas.txt";
int recipe() {
#ifndef __SWITCH__
    if (const char* e = getenv("GONDOG_RECIPE")) return atoi(e);
#endif
    return kRecipe;
}
// Sin anotar = la primera (la hizo el NSP 81 o esta app antes de llevar la cuenta).
int applied() {
    core::Bytes b;
    return core::read_file(kMark, b) && !b.empty() ? atoi(std::string(b.begin(), b.end()).c_str()) : 1;
}

struct Image {
#ifdef __SWITCH__
    FsFile f[64];
#else
    int f[64];
    std::string where;
#endif
    uint64_t size[64];
    int n = 0;
    O2nDietIo io = {this, 0, rd, wr, fl};

    int fd = -1; // la que viene en el NSP instalado: un solo archivo, y de leer
    std::mutex mu;
    static constexpr const char* kTitle = "/romfs.img";

    explicit Image(const std::string& dir, bool only_read = false) {
        const size_t t = strlen(kTitle);
        struct stat ts;
        if (dir.size() > t && !dir.compare(dir.size() - t, t, kTitle)) {
            if (stat(dir.c_str(), &ts) || (fd = open(dir.c_str(), O_RDONLY | O_BINARY)) < 0) return;
            size[n++] = io.size = ts.st_size;
            return;
        }
#ifdef __SWITCH__
        FsFileSystem* sd = fsdevGetDeviceFileSystem("sdmc");
        while (sd && n < 64) {
            char p[FS_MAX_PATH] = {0};
            snprintf(p, sizeof(p), "%s/%d", dir.c_str() + dir.find(':') + 1, n);
            s64 z = 0;
            if (R_FAILED(fsFsOpenFile(sd, p, only_read ? FsOpenMode_Read : FsOpenMode_Read | FsOpenMode_Write, &f[n]))) break;
            if (R_FAILED(fsFileGetSize(&f[n], &z)) || z <= 0) { fsFileClose(&f[n]); break; }
#else
        where = dir + "/";
        while (n < 64) {
            struct stat st;
            if ((f[n] = open((dir + "/" + std::to_string(n)).c_str(), (only_read ? O_RDONLY : O_RDWR) | O_BINARY)) < 0) break;
            fstat(f[n], &st);
            uint64_t z = st.st_size;
#endif
            size[n++] = z;
            io.size += z;
        }
    }
    ~Image() {
        if (fd >= 0) { close(fd); return; }
        while (n--)
#ifdef __SWITCH__
            fsFileClose(&f[n]);
#else
            close(f[n]);
#endif
    }
    int move(uint64_t off, uint8_t* b, size_t len, bool write) {
        if (fd >= 0) {
            std::lock_guard<std::mutex> l(mu);
            if (write || off > size[0] || len > size[0] - off || lseek(fd, (off_t)off, SEEK_SET) != (off_t)off) return 1;
            while (len) {
                const ssize_t m = read(fd, b, std::min<size_t>(len, 4u << 20));
                if (m <= 0) return 1;
                b += m;
                len -= m;
            }
            return 0;
        }
        for (int k = 0; k < n && len; k++) {
            if (off >= size[k]) { off -= size[k]; continue; }
            size_t m = len < size[k] - off ? len : (size_t)(size[k] - off);
#ifdef __SWITCH__
            u64 got = m;
            ::Result rc = write ? fsFileWrite(&f[k], (s64)off, b, m, FsWriteOption_None)
                              : fsFileRead(&f[k], (s64)off, b, m, FsReadOption_None, &got);
            if (R_FAILED(rc) || got != m) return 1;
#else
            if (!cable::need(where + std::to_string(k), off, m)) return 1;
            if ((write ? pwrite(f[k], b, m, off) : pread(f[k], b, m, off)) != (ssize_t)m) return 1;
#endif
            b += m;
            len -= m;
            off = 0;
        }
        return len != 0;
    }
    static int rd(void* c, uint64_t o, void* b, size_t n) { return ((Image*)c)->move(o, (uint8_t*)b, n, false); }
    static int wr(void* c, uint64_t o, const void* b, size_t n) { return ((Image*)c)->move(o, (uint8_t*)b, n, true); }
    static int fl(void* c) {
#ifdef __SWITCH__
        Image* i = (Image*)c;
        for (int k = 0; k < i->n; k++)
            if (R_FAILED(fsFileFlush(&i->f[k]))) return 1;
#else
        (void)c;
#endif
        return 0;
    }
    Image(const Image&) = delete;
};
// Las herramientas de PC de antes (comprimir-texturas) no dejan marca. Entonces se mira el contenido: una
// muestra repartida de texturas, y basta una con niveles de sobra para saber que falta comprimir.
constexpr size_t kSample = 400;
const std::string kSeen = std::string(core::kData) + "/texturas-vistas.txt";
bool g_found = false;

uint64_t u64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
uint32_t u32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

bool already_cut(Image& img, const std::string& game, uint32_t size) {
    struct stat st;
    // Una pausa de esta app: faltan texturas, o al menos la tabla de tamaños.
    if (!stat((game + "/texture-diet.list").c_str(), &st)) return false;
    uint8_t h[0x50];
    if (img.io.size < sizeof(h) || img.move(0, h, sizeof(h), false) || u64(h) != 0x50) return false;
    uint64_t at = u64(h + 0x38), n = u64(h + 0x40), data = u64(h + 0x48);
    if (n < 0x20 || n > (64u << 20) || at > img.io.size || n > img.io.size - at || data > img.io.size) return false;
    core::Bytes t(n);
    if (img.move(at, t.data(), n, false)) return false;
    // La tabla dice el tamaño de cada archivo: si no cambió, la respuesta de la otra vez sigue valiendo.
    std::string now = std::to_string(size) + " " + core::sha_hex(t.data(), t.size());
    core::Bytes seen;
    if (core::read_file(kSeen, seen) && std::string(seen.begin(), seen.end()) == now) return true;

    struct Tex { uint64_t off; uint32_t size; };
    std::vector<Tex> v;
    for (uint64_t e = 0; e + 0x20 <= n;) {
        uint64_t len = u32(&t[e + 0x1C]), off = u64(&t[e + 8]), sz = u64(&t[e + 0x10]);
        if (len > n - e - 0x20) return false;
        if (len >= 8 && !memcmp(&t[e + 0x20 + len - 8], ".bntx.zs", 8) && sz >= 16 && sz <= (4u << 20) &&
            off <= img.io.size - data && sz <= img.io.size - data - off)
            v.push_back({data + off, (uint32_t)sz});
        e += 0x20 + ((len + 3) & ~3ull);
    }
    if (v.empty()) return false;
    std::sort(v.begin(), v.end(), [](const Tex& a, const Tex& b) { return a.off < b.off; });
    size_t count = std::min(kSample, v.size()), good = 0;
    core::Bytes z, plain;
    for (size_t i = 0; i < count; i++) {
        const Tex& x = v[count > 1 ? i * (v.size() - 1) / (count - 1) : 0];
        z.resize(x.size);
        if (img.move(x.off, z.data(), x.size, false)) return false;
        unsigned long long pn = ZSTD_getFrameContentSize(z.data(), z.size());
        if (pn < 0x60 || pn > (6u << 20)) continue; // las mismas que deja quietas la compresión
        plain.resize(pn);
        if (ZSTD_decompress(plain.data(), pn, z.data(), z.size()) != pn) continue;
        int64_t m = o2n_diet_bntx(plain.data(), pn, size);
        if (m > 0) return false;
        good += m == 0;
    }
    if (good < count / 2) return false; // casi nada se pudo leer: mejor no afirmar nada
    core::make_dirs(core::kData);
    core::write_file(kSeen, core::Bytes(now.begin(), now.end()));
    return true;
}
// Comprimir cambia tamaños en la tabla (última parte), texturas (3 y 4), la tabla de memoria (2) y las luces (0). Quien
// después copia encima solo algunas de las partes originales deja datos de una clase con tamaños de la otra, y el juego
// ya no abre. Los datos están enteros y en su sitio: basta con anotar lo que de verdad ocupa cada uno.
struct Zs { uint64_t off, room, fe; uint32_t size; bool tex; };
bool table_of(Image& img, core::Bytes& t, uint64_t& at, std::vector<Zs>& v) {
    uint8_t h[0x50];
    if (img.io.size < sizeof(h) || img.move(0, h, sizeof(h), false) || u64(h) != 0x50) return false;
    at = u64(h + 0x38);
    const uint64_t n = u64(h + 0x40), data = u64(h + 0x48);
    if (n < 0x20 || n > (64u << 20) || at > img.io.size || n > img.io.size - at || data > img.io.size) return false;
    t.resize(n);
    if (img.move(at, t.data(), n, false)) return false;
    std::vector<uint64_t> all;
    for (uint64_t e = 0; e + 0x20 <= n;) {
        const uint64_t len = u32(&t[e + 0x1C]), off = u64(&t[e + 8]), sz = u64(&t[e + 0x10]);
        if (len > n - e - 0x20) return false;
        auto is = [&](const char* s) { size_t k = strlen(s); return len >= k && !memcmp(&t[e + 0x20 + len - k], s, k); };
        const bool tex = is(".bntx.zs");
        if (off > img.io.size - data) return false;
        all.push_back(data + off);
        if (sz >= 16 && sz <= (16u << 20) && (tex || is("meta.bkprmb.zs") || is(".rsizetable.zs"))) v.push_back({data + off, 0, e, (uint32_t)sz, tex});
        e += 0x20 + ((len + 3) & ~3ull);
    }
    std::sort(all.begin(), all.end());
    std::sort(v.begin(), v.end(), [](const Zs& a, const Zs& b) { return a.off < b.off; });
    for (Zs& z : v) {
        auto next = std::upper_bound(all.begin(), all.end(), z.off);
        z.room = std::min<uint64_t>((next == all.end() ? at : *next) - z.off, 16u << 20);
    }
    return !v.empty();
}
// Lo que ocupa de verdad. 0: ahí no hay un archivo entero. img_err: no se pudo leer.
uint32_t true_size(const uint8_t* b, uint64_t n) {
    size_t r = ZSTD_findFrameCompressedSize(b, n);
    return ZSTD_isError(r) ? 0 : (uint32_t)r;
}
bool mixed(Image& img) {
    core::Bytes t, b;
    uint64_t at;
    std::vector<Zs> v;
    if (!table_of(img, t, at, v)) return false;
    // Todo lo que no es textura, y unas cuantas texturas de cada parte.
    std::map<int, std::vector<const Zs*>> part;
    std::vector<const Zs*> look;
    for (const Zs& z : v) {
        if (!z.tex) { look.push_back(&z); continue; }
        uint64_t o = z.off;
        int k = 0;
        while (k < img.n && o >= img.size[k]) o -= img.size[k++];
        part[k].push_back(&z);
    }
    for (auto& [k, p] : part)
        for (size_t i = 0; i < p.size(); i += p.size() / 24 + 1) look.push_back(p[i]);
    std::sort(look.begin(), look.end(), [](const Zs* a, const Zs* b) { return a->off < b->off; });
    for (const Zs* z : look) {
        b.resize(std::min<uint64_t>(z->size, z->room));
        if (img.move(z->off, b.data(), b.size(), false)) return false;
        if (true_size(b.data(), b.size()) != z->size) return true;
    }
    return false;
}

struct Prog {
    std::atomic<uint64_t>&done, &total;
    const std::atomic<bool>& stop;
};
bool progress(void* c, uint64_t d, uint64_t t) {
    Prog* p = (Prog*)c;
    p->done = d;
    p->total = t;
    return !p->stop;
}
} // namespace

static std::string where(const std::string& game) {
    const std::string t = title::reading();
    return t.empty() ? image_dir(game) : t + Image::kTitle;
}
bool on_card(const std::string& game) {
    const std::string dir = game.empty() ? "" : image_dir(game);
    return !dir.empty() && open_parts(dir);
}
void* image_open(const std::string& game) {
    std::string dir = where(game);
    if (dir.empty()) return nullptr;
    Image* i = new Image(dir, true);
    if (i->n) return i;
    delete i;
    return nullptr;
}
bool image_read(void* i, uint64_t off, void* b, size_t n) { return !((Image*)i)->move(off, (uint8_t*)b, n, false); }
void image_close(void* i) { delete (Image*)i; }

bool found() { return g_found; }

std::shared_ptr<Opened> open_parts(const std::string& dir) {
    struct Own : Opened {
        Image img;
        explicit Own(const std::string& d) : img(d, true) {
            io = &img.io;
            parts.assign(img.size, img.size + img.n);
        }
    };
    auto o = std::make_shared<Own>(dir);
    return o->img.n ? o : nullptr;
}
std::shared_ptr<Opened> open_image(const std::string& game) {
    std::string dir = where(game);
    return dir.empty() ? nullptr : open_parts(dir);
}
uint32_t limit(const std::string& game) { return texture_size(game); }

// texdiet.c es C y siempre habla inglés.
static std::string diet_error(const char* e) {
    if (gd_en) return e;
    static const char* const t[][2] = {
        {"The recovery file belongs to a different game image.", "El archivo de recuperación es de otra copia del juego."},
        {"Could not save the game files.", "No se pudieron guardar los archivos del juego."},
        {"Could not save the file table for this game.", "No se pudo guardar la tabla de archivos del juego."},
        {"Could not save the texture list.", "No se pudo guardar la lista de texturas."},
        {"Could not remove the recovery file.", "No se pudo borrar el archivo de recuperación."},
        {"Could not save the recovery file.", "No se pudo guardar el archivo de recuperación."},
        {"Could not save the recovery file. Check the free space on the SD card.", "No se pudo guardar el archivo de recuperación. Mira si queda espacio en la SD."},
        {"Could not remove the damaged recovery file.", "No se pudo borrar el archivo de recuperación dañado."},
        {"A texture file is too large to process.", "Un archivo de texturas es demasiado grande."},
        {"Could not save the compression status.", "No se pudo anotar que ya está comprimido."},
        {"The game files do not form a valid RomFS image.", "Los archivos del juego no son correctos o falta alguno."},
        {"Could not load the game files. Check the files and available memory.", "No se pudieron leer los archivos del juego, o falta memoria."},
        {"The file table for this game is damaged.", "La tabla de archivos del juego está dañada."},
        {"There is not enough memory to continue.", "No hay memoria suficiente para seguir."},
        {"No textures were found in the game files.", "No hay texturas en los archivos del juego."},
        {"Could not read the game files.", "No se pudieron leer los archivos del juego."},
    };
    for (auto& p : t)
        if (!strcmp(e, p[0])) return p[1];
    return e;
}
State check(const std::string& game) {
    g_found = false;
    if (!title::reading().empty()) return InTitle;
    if (game.empty()) return Unknown;
    if (o2n_diet_pending(game.c_str())) return Halfway;
    std::string dir = image_dir(game);
    if (dir.empty()) return NoImage;
    uint32_t t = texture_size(game);
    if (t != 128 && t != 256) return NotNeeded;
    Image img(dir, true); // solo leer: la consola no deja abrir para escribir lo que otro tiene abierto
    if (!img.n) return NoImage;
    if (mixed(img)) return Mixed;
    if (!o2n_diet_is_done(&img.io, game.c_str(), t)) {
        if (!already_cut(img, game, t)) return Ready;
        g_found = true;
    }
    return applied() < recipe() ? Outdated : Done;
}

Result repair(const std::string& game, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop) {
    Result r;
    if (title::running() == title::Game) { r.err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return r; }
    std::string dir = image_dir(game);
    if (dir.empty()) { r.err = tr_ui("No encuentro la imagen del juego.", "GonDog couldn’t find the game image."); return r; }
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    [&] {
        Image img(dir);
        core::Bytes t, win;
        uint64_t at, win_at = 0;
        std::vector<Zs> v;
        if (!img.n || !table_of(img, t, at, v)) { r.err = tr_ui("La imagen del juego no se entiende. Copia otra vez los archivos de romfs.o2n-image desde tu PC.", "GonDog can’t read the game image. Restore the original romfs.o2n-image folder from your computer."); return; }
        total = v.size();
        uint64_t lo = t.size(), hi = 0;
        int bad = -1;
        for (const Zs& z : v) {
            if (stop) { r.rc = 1; return; } // todavía no se escribió nada
            if (z.off < win_at || z.off + z.room > win_at + win.size()) {
                win_at = z.off;
                win.resize(std::min<uint64_t>(std::max<uint64_t>(z.room, 4u << 20), img.io.size - z.off));
                if (img.move(win_at, win.data(), win.size(), false)) { r.err = tr_ui("No se pudo leer el juego de la SD.", "Could not read the game from the SD card."); return; }
            }
            const uint32_t n = true_size(&win[z.off - win_at], z.room);
            if (!n) {
                uint64_t o = z.off;
                for (bad = 0; bad < img.n && o >= img.size[bad];) o -= img.size[bad++];
                break;
            }
            if (n != z.size) {
                const uint64_t w = n;
                memcpy(&t[z.fe + 0x10], &w, 8);
                lo = std::min(lo, z.fe);
                hi = std::max(hi, z.fe + 0x20);
                r.cut++;
            }
            done++;
        }
        if (bad >= 0) { r.err = tr_ui("El archivo ", "File ") + std::to_string(bad) + tr_ui(" de romfs.o2n-image está dañado de verdad. Cópialo otra vez desde tu PC.", " in romfs.o2n-image is damaged. Replace it with the original from your computer."); return; }
        // Si se corta aquí no pasa nada: al volver se calcula igual, desde los datos.
        if (lo < hi && (img.move(at + lo, &t[lo], hi - lo, true) || Image::fl(&img))) { r.err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card."); return; }
        unlink((game + "/texture-diet.done").c_str()); // que se vuelva a mirar qué está comprimido y qué no
        unlink(kSeen.c_str());
        r.rc = 0;
    }();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return r;
}

Result run(const std::string& game, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total,
           const std::atomic<bool>& stop) {
    Result r;
    if (title::running() == title::Game) { r.err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return r; }
    std::string dir = image_dir(game);
    uint32_t t = texture_size(game);
    if (dir.empty() || (t != 128 && t != 256)) { r.err = tr_ui("No encuentro la imagen del juego.", "GonDog couldn’t find the game image."); return r; }
    title::begin_work();
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
#endif
    {
        Image img(dir);
        Prog p{done, total, stop};
        O2nDietStats st = {};
        char e[200] = "";
        // Con las texturas ya hechas (aquí o con otra herramienta) solo falta la luz: segundos.
        bool cut = img.n && (o2n_diet_is_done(&img.io, game.c_str(), t) ||
                             (!o2n_diet_pending(game.c_str()) && already_cut(img, game, t)));
        if (!img.n) r.rc = -1;
        else if (!cut) r.rc = o2n_diet_run(&img.io, game.c_str(), t, progress, &p, &st, e, sizeof(e));
        else r.rc = 0;
        core::trace(r.rc == 0 ? "comprimir: texturas listas, sigue la luz" : r.rc == 1 ? "comprimir: en pausa" : "comprimir: error");
        if (r.rc == 0 && recipe() >= 2) r.rc = o2n_diet_lights(&img.io, game.c_str(), &r.lights, &r.lights_left, e, sizeof(e));
        core::trace("comprimir: luz lista");
        r.err = diet_error(e);
        if (r.rc < 0 && r.err.empty())
            r.err = tr_ui("No se pudo leer el juego de la SD.", "Could not read the game from the SD card.");
        r.cut = st.cut;
        if (r.rc == 0) {
            std::string v = std::to_string(recipe());
            core::make_dirs(core::kData);
            core::write_file(kMark, core::Bytes(v.begin(), v.end()));
        }
        r.before = st.plain0;
        r.after = st.plain1;
    }
#ifdef __SWITCH__
    appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
#endif
    title::end_work();
    return r;
}
} // namespace diet
