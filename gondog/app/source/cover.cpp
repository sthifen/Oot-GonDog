#include "cover.hpp"

#include <dirent.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>

#include "language.hpp"
#include "stb_image.h"
#include "stb_image_write.h"

using core::Bytes;

namespace {
constexpr size_t kHead = 0xC00, kBlock = 0x4000, kMaxIcon = 0x20000;
#ifdef __SWITCH__
const std::string kOwn = "romfs:/portadas";
#else
const std::string kOwn = "romfs/portadas";
#endif
std::string data(const char* n) { return std::string(core::kData) + "/portada/" + n; }
template <class V> void put(Bytes& b, size_t at, V v) { memcpy(&b[at], &v, sizeof(v)); }
template <class V> V get(const Bytes& b, size_t at) { V v; memcpy(&v, &b[at], sizeof(v)); return v; }
size_t up(size_t n, size_t a) { return (n + a - 1) / a * a; }

uint32_t name_hash(const std::string& s) {
    uint32_t h = 123456789u; // la carpeta raíz es la 0
    for (unsigned char c : s) h = ((h >> 5) | (h << 27)) ^ c;
    return h;
}
// RomFS con archivos en la raíz.
Bytes romfs(const std::vector<core::File>& v) {
    constexpr uint32_t none = 0xFFFFFFFF;
    const uint32_t buckets = std::max<uint32_t>(3, v.size() | 1);
    Bytes b(0x200), table;
    std::vector<uint32_t> bucket(buckets, none);
    for (size_t i = 0; i < v.size(); i++) {
        const auto& f = v[i];
        const uint32_t at = table.size(), h = name_hash(f.name) % buckets;
        b.resize(up(b.size(), 16));
        table.resize(at + 0x20 + up(f.name.size(), 4));
        put<uint32_t>(table, at, 0);
        put<uint32_t>(table, at + 4, i + 1 < v.size() ? (uint32_t)table.size() : none);
        put<uint64_t>(table, at + 8, b.size() - 0x200);
        put<uint64_t>(table, at + 16, f.data.size());
        put<uint32_t>(table, at + 24, bucket[h]);
        put<uint32_t>(table, at + 28, f.name.size());
        memcpy(&table[at + 32], f.name.data(), f.name.size());
        bucket[h] = at;
        b.insert(b.end(), f.data.begin(), f.data.end());
    }
    b.resize(up(b.size(), 16));
    uint64_t head[10] = {0x50};
    auto add = [&](int k, const void* p, size_t n) {
        head[k] = b.size();
        head[k + 1] = n;
        b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n);
    };
    const uint32_t dirs[3] = {0, none, none}, root[6] = {0, none, none, 0, none, 0};
    add(1, dirs, sizeof(dirs));
    add(3, root, sizeof(root));
    add(5, bucket.data(), bucket.size() * 4);
    add(7, table.data(), table.size());
    head[9] = 0x200;
    memcpy(&b[0], head, sizeof(head));
    return b;
}
bool ends(const std::string& s, const char* e) {
    const size_t n = strlen(e);
    return s.size() > n && !strcasecmp(s.c_str() + s.size() - n, e);
}
std::vector<std::string> pictures(const std::string& dir) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            if (n[0] != '.' && (ends(n, ".jpg") || ends(n, ".jpeg") || ends(n, ".png"))) v.push_back(n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end());
    return v;
}
constexpr const char* kFirst = "trifuerza.jpg";
std::string mine() { return std::string(core::kData) + "/portadas"; }
bool put_it(const Bytes& jpg, std::string& err) {
    Bytes base, nacp, nca;
    bool changed = false;
    if (!title::control_get(base, nacp, changed, err)) return false;
    if (jpg.empty()) return !changed || title::control_put(base, err);
    return cover::build(base, nacp, jpg, nca, err) && title::control_put(nca, err);
}
} // namespace

namespace cover {
bool build(const Bytes& base, const Bytes& nacp, const Bytes& jpg, Bytes& out, std::string& err) {
    err = tr_ui("El archivo del ícono no se entiende.", "The icon file could not be read.");
    if (base.size() < kHead || nacp.size() != 0x4000 || jpg.empty() || jpg.size() > kMaxIcon) return false;
    out.assign(base.begin(), base.begin() + kHead);
    if (!title::header_crypt(out.data(), false)) { err = tr_ui("La consola no dejó preparar el ícono.", "The console did not allow the icon to be prepared."); return false; }
    // NCA3, de tipo Control, con una sola sección: RomFS con sus huellas (IVFC).
    if (memcmp(&out[0x200], "NCA3", 4) || out[0x205] != 2 || get<uint64_t>(out, 0x210) != core::kTitleId || get<uint32_t>(out, 0x250) ||
        out[0x402] != 0 || out[0x403] != 3 || memcmp(&out[0x408], "IVFC", 4))
        return false;
    // El HOME usa el del idioma de la consola y, si no está, el primero que anuncia control.nacp.
    Bytes level[6];
    level[5] = romfs({{"control.nacp", nacp}, {"icon_AmericanEnglish.dat", jpg}});
    size_t real[6];
    real[5] = level[5].size();
    level[5].resize(up(real[5], kBlock));
    for (int i = 4; i >= 0; i--) {
        const Bytes& of = level[i + 1];
        const size_t n = of.size() / kBlock;
        level[i].resize(up(n * 32, kBlock));
        real[i] = level[i].size();
        for (size_t k = 0; k < n; k++) title::sha256(&of[k * kBlock], kBlock, &level[i][k * 32]);
    }
    if (level[0].size() != kBlock) return false;
    uint64_t at = 0;
    for (int i = 0; i < 6; i++) {
        put<uint64_t>(out, 0x408 + 0x10 + i * 0x18, at);
        put<uint64_t>(out, 0x408 + 0x18 + i * 0x18, real[i]);
        put<uint32_t>(out, 0x408 + 0x20 + i * 0x18, 14);
        at += level[i].size();
    }
    title::sha256(level[0].data(), kBlock, &out[0x408 + 0xC0]);
    out[0x404] = 1; // la sección va sin cifrar
    title::sha256(&out[0x400], 0x200, &out[0x280]);
    const uint64_t size = kHead + at;
    put<uint32_t>(out, 0x240, kHead / 0x200);
    put<uint32_t>(out, 0x244, size / 0x200);
    put<uint64_t>(out, 0x208, size);
    if (!title::header_crypt(out.data(), true)) return false;
    for (auto& l : level) out.insert(out.end(), l.begin(), l.end());
    err.clear();
    return true;
}

namespace {
// Un trozo de la imagen, promediando los puntos que caen en cada uno de los W x H.
Bytes scaled(const stbi_uc* px, int w, int h, double x0, double y0, double sw, double sh, int W, int H) {
    const double kx = sw / W, ky = sh / H;
    Bytes rgb((size_t)W * H * 3);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const double ax = x0 + x * kx, bx = ax + kx, ay = y0 + y * ky, by = ay + ky;
            double s[3] = {}, all = 0;
            for (int j = (int)ay; j < std::min<double>(h, by); j++)
                for (int i = (int)ax; i < std::min<double>(w, bx); i++) {
                    const double f = (std::min(bx, i + 1.0) - std::max(ax, (double)i)) * (std::min(by, j + 1.0) - std::max(ay, (double)j));
                    if (f <= 0) continue;
                    const stbi_uc* p = px + ((size_t)j * w + i) * 4;
                    for (int q = 0; q < 3; q++) s[q] += f * p[q] * p[3] / 255.0; // lo transparente queda negro
                    all += f;
                }
            for (int q = 0; q < 3; q++) rgb[((size_t)y * W + x) * 3 + q] = (uint8_t)std::clamp(all > 0 ? s[q] / all + 0.5 : 0.0, 0.0, 255.0);
        }
    return rgb;
}
stbi_uc* open_picture(const Bytes& img, int& w, int& h) {
    int c = 0;
    if (!stbi_info_from_memory(img.data(), (int)img.size(), &w, &h, &c) || w < 16 || h < 16 || (int64_t)w * h > 40000000) return nullptr;
    return stbi_load_from_memory(img.data(), (int)img.size(), &w, &h, &c, 4);
}
void to_jpg(const Bytes& rgb, int w, int h, int q, Bytes& jpg) {
    jpg.clear();
    stbi_write_jpg_to_func([](void* o, void* p, int n) { auto& b = *(Bytes*)o; b.insert(b.end(), (uint8_t*)p, (uint8_t*)p + n); }, &jpg, w, h, 3, rgb.data(), q);
}
} // namespace

bool shrink(const Bytes& img, int wide, Bytes& jpg) {
    int w = 0, h = 0;
    stbi_uc* px = open_picture(img, w, h);
    if (!px) return false;
    const int W = std::min(w, wide), H = std::max(1, (int)((int64_t)h * W / w));
    const Bytes rgb = scaled(px, w, h, 0, 0, w, h, W, H);
    stbi_image_free(px);
    to_jpg(rgb, W, H, 88, jpg);
    return !jpg.empty();
}

bool to_icon(const Bytes& img, Bytes& jpg) {
    int w = 0, h = 0;
    stbi_uc* px = open_picture(img, w, h);
    if (!px) return false;
    constexpr int N = 256;
    const double side = std::min(w, h); // el cuadrado del centro
    const Bytes rgb = scaled(px, w, h, (w - side) / 2, (h - side) / 2, side, side, N, N);
    stbi_image_free(px);
    for (int q : {93, 85, 70, 50}) {
        to_jpg(rgb, N, N, q, jpg);
        if (!jpg.empty() && jpg.size() <= kMaxIcon) return true;
    }
    return false;
}

std::vector<Item> list() {
    static const struct { const char *file, *es, *en; } own[] = {
        {"trifuerza.jpg", "Trifuerza", "Triforce"}, {"ocarina.jpg", "Ocarina", "Ocarina"}, {"bosque.jpg", "Bosque", "Forest"},
        {"llanura.jpg", "Atardecer", "Sunset"},     {"espada.jpg", "Espada", "Sword"},     {"lago.jpg", "Lago", "Lake"},
        {"volcan.jpg", "Volcán", "Volcano"},        {"luna.jpg", "Noche", "Night"},
    };
    std::vector<Item> v;
    v.push_back({"", tr_ui("Sin portada", "No cover"), {}});
    for (auto& o : own) {
        Item it{o.file, tr_ui(o.es, o.en), {}};
        if (core::read_file(kOwn + "/" + o.file, it.img)) v.push_back(std::move(it));
    }
    core::make_dirs(mine());
    size_t n = 0;
    for (auto& f : pictures(mine())) {
        if (++n > 40) break;
        Item it{"mia:" + f, f.substr(0, f.rfind('.')), {}};
        Bytes raw;
        if (core::read_file(mine() + "/" + f, raw) && to_icon(raw, it.img)) v.push_back(std::move(it));
    }
    return v;
}
bool forget(const std::string& id) { return !id.compare(0, 4, "mia:") && id.find('/') == std::string::npos && !unlink((mine() + "/" + id.substr(4)).c_str()); }
std::string current() {
    Bytes b;
    const std::string s = core::read_file(data("cual.txt"), b) ? std::string(b.begin(), b.end()) : "";
    return s == "-" ? "" : s;
}
bool apply(const Item& it, std::string& err) {
    if (title::running() == title::Game) { err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return false; }
    Bytes jpg;
    if (!it.id.empty() && !to_icon(it.img, jpg)) { err = tr_ui("Esa imagen no se puede leer. Usa un JPG o PNG.", "That picture can’t be read. Use a JPG or PNG."); return false; }
    core::make_dirs(data("original"));
    title::begin_work();
    bool ok = put_it(jpg, err);
    title::end_work();
    if (!ok) return false;
    if (it.id.empty()) {
        core::write_file(data("cual.txt"), Bytes(1, '-')); // elegida así: keep() no pone la de siempre
        unlink(data("puesta.jpg").c_str());
    } else {
        core::write_file(data("puesta.jpg"), jpg);
        core::write_file(data("cual.txt"), Bytes(it.id.begin(), it.id.end()));
    }
    return true;
}
void keep() {
    Bytes jpg, base, nacp;
    bool changed = false;
    std::string err;
    if (title::installed_cnmt().empty()) return;
    if (!core::exists(data("cual.txt"))) { // nunca ha elegido: el juego viene sin ninguna
        for (auto& it : list())
            if (it.id == kFirst) { cover::apply(it, err); return; }
        return;
    }
    if (current().empty() || !core::read_file(data("puesta.jpg"), jpg)) return;
    if (!title::control_get(base, nacp, changed, err) || changed) return;
    core::trace("poner otra vez la portada");
    put_it(jpg, err);
}
} // namespace cover
