#include "language.hpp"
#include "files.hpp"
#include "cable.hpp"

#include <sys/stat.h>

#include <algorithm>
#include <cstring>

namespace files {
namespace {
const std::string kUp = "updates/" + std::to_string(core::kGameUpdate) + "/";
constexpr uint64_t kPart = 0xFFFF0000; // cada trozo de romfs.o2n-image, menos el último
uint64_t size_of(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) ? 0 : (uint64_t)st.st_size;
}
bool head(const std::string& p, uint64_t at, void* b, size_t n) {
    if (!cable::need(p, at, n)) return false;
    FILE* f = fopen(p.c_str(), "rb");
    bool ok = f && !fseek(f, (long)at, SEEK_SET) && fread(b, 1, n, f) == n;
    if (f) fclose(f);
    return ok;
}
// Cuánto debe medir según su propia cabecera; 0 si no lo dice. Así se nota una copia cortada.
uint64_t says(const std::string& p, const std::string& name) {
    uint8_t h[0x80] = {0};
    if (!head(p, 0, h, sizeof(h))) return 0;
    auto u = [&](size_t o) { uint32_t v; memcpy(&v, h + o, 4); return (uint64_t)v; };
    uint64_t z = 0;
    if (!memcmp(h, "NSO0", 4)) {
        for (int i = 0; i < 3; i++) z = std::max(z, u(0x10 + 16 * i) + u(0x60 + 4 * i));
    } else if (name == "main.npdm") z = std::max(u(0x70) + u(0x74), u(0x78) + u(0x7c));
    else if (!memcmp(h, "O2NSHPK1", 8) && u(8) <= 400000) {
        core::Bytes t(u(8) * 16);
        if (!t.empty() && !head(p, 16, t.data(), t.size())) return ~0ull; // ni el índice está entero
        for (size_t e = 0; e < t.size(); e += 16) {
            uint32_t o, n;
            memcpy(&o, &t[e + 8], 4);
            memcpy(&n, &t[e + 12], 4);
            z = std::max(z, (uint64_t)o + n);
        }
    }
    else if (!memcmp(h, "O2NROVL1", 8) && u(8) <= 4096) { // los videos
        core::Bytes t(u(8) * 0x140);
        if (!t.empty() && !head(p, 16, t.data(), t.size())) return ~0ull;
        for (size_t e = 0; e < t.size(); e += 0x140) {
            uint64_t n, o;
            memcpy(&n, &t[e + 0x110], 8);
            memcpy(&o, &t[e + 0x118], 8);
            z = std::max(z, o + n);
        }
    }
    return z;
}
} // namespace

std::string home(const std::string& game) { return game.empty() ? std::string(core::kGames) + "/oot-test" : game; }

std::string refuse(const std::string& path, const uint8_t* b, size_t n) {
    const std::string name = path.substr(path.rfind('/') + 1);
    auto is = [&](const char* m, size_t l) { return n >= l && !memcmp(b, m, l); };
    if (name == "main") {
        if (!is("NSO0", 4) || n < 0x50) return tr_ui("Ese main está dañado o no es del juego.", "This main file is damaged or isn’t from the game.");
        if (memcmp(b + 0x40, core::kGameMain, 16)) return tr_ui("Ese main es de otra versión del juego. Hace falta la actualización ", "This main file is from another version of the game. You need update ") + std::to_string(core::kGameUpdate) + ".";
    } else if (name == "rtld" || !name.compare(0, 3, "sdk") || !name.compare(0, 6, "subsdk")) {
        if (!is("NSO0", 4)) return tr_ui("Ese ", "This ") + name + tr_ui(" está dañado o no es del juego.", " file is damaged or isn’t from the game.");
    } else if (name == "main.npdm") {
        if (!is("META", 4)) return tr_ui("Ese main.npdm está dañado o no es del juego.", "This main.npdm file is damaged or isn’t from the game.");
    } else if (name == "0") {
        if (!is("\x50\0\0\0\0\0\0\0", 8)) return tr_ui("Ese archivo 0 no es de romfs.o2n-image.", "This file 0 isn’t from romfs.o2n-image.");
    } else if (name == "shaders.pack") {
        if (is("O2NSHPK", 7) && b[7] != '1') return tr_ui("Esos shaders son del Ounce2NX normal. Hacen falta los de la versión para Zelda.", "These shaders were made with the regular Ounce2NX. You need the ones made with the Zelda version.");
        if (!is("O2NSHPK1", 8)) return tr_ui("Ese shaders.pack está dañado.", "This shaders.pack file is damaged.");
    }
    return "";
}

static const std::string kPlaces[] = {kUp + "romfs", "base/romfs", "romfs"}; // donde el juego busca sus archivos
std::vector<Piece> check(const std::string& game) {
    std::vector<Piece> v;
    if (!title::reading().empty()) return v; // está todo en el NSP instalado
    const std::string dir = home(game) + "/";
    auto add = [&](const std::string& path, uint64_t want = 0) {
        Piece p{path, Missing, ""};
        uint8_t b[0x50] = {0};
        if (uint64_t z = size_of(dir + path)) {
            head(dir + path, 0, b, std::min<uint64_t>(z, sizeof(b)));
            p.why = refuse(path, b, std::min<uint64_t>(z, sizeof(b)));
            if (p.why.empty() && z < std::max(want, path.find("romfs.") == std::string::npos ? says(dir + path, p.name()) : 0)) p.why = tr_ui("El archivo ", "File ") + p.name() + tr_ui(" está incompleto. Cópialo otra vez.", " is incomplete. Copy it again.");
            p.state = p.why.empty() ? Ok : Bad;
        }
        v.push_back(p);
    };
    // La copia que arrancaría puede estar en otra carpeta válida: si sirve, no se pide nada.
    const core::GameCopy copy = core::game_copy(game);
    const bool good = copy.state == core::GameCopy::Good;
    auto rel = [&](const std::string& p, const std::string& si_no) { return p.compare(0, dir.size(), dir) ? si_no : p.substr(dir.size()); };
    const std::string exe = good ? rel(copy.exefs, kUp + "exefs/") : kUp + "exefs/";
    for (const char* n : {"main", "main.npdm", "rtld", "sdk", "subsdk0"}) {
        add(exe + n);
        if (good && v.back().name() == "main" && v.back().why.find("incompleto") == std::string::npos) v.back() = {v.back().path, Ok, ""};
    }
    const std::string here = diet::image_dir(game);
    if (here.empty() && std::any_of(std::begin(kPlaces), std::end(kPlaces), [&](const std::string& p) { return core::exists(dir + p + "/Pack/ZsDic.pack.zs") || core::exists(dir + p + ".o2n-pack/index"); })) {
        // el juego en archivos sueltos, o en un paquete: también arranca
    } else {
        const std::string img = rel(here.empty() ? "" : here + "/", kUp + "romfs.o2n-image/");
        // Cuánto debe medir en total: donde termina el último archivo del juego.
        uint64_t h[10] = {0}, need = 0, least = 0; // least: hasta donde llega la lista de archivos, si no se pudo leer entera
        if (head(dir + img + "0", 0, h, sizeof(h)) && h[0] == 0x50 && h[8] < (64u << 20)) {
            core::Bytes t(h[8]);
            least = h[7] + h[8];
            uint64_t at = h[7];
            size_t got = 0;
            for (int i = 0; i < 64 && got < t.size(); i++) {
                const uint64_t z = size_of(dir + img + std::to_string(i));
                if (!z) break;
                if (at < z) {
                    size_t m = std::min<uint64_t>(t.size() - got, z - at);
                    if (!head(dir + img + std::to_string(i), at, &t[got], m)) break;
                    got += m;
                    at = 0;
                } else at -= z;
            }
            for (size_t e = 0; got == t.size() && e + 0x20 <= t.size();) {
                uint64_t o, z;
                uint32_t l;
                memcpy(&o, &t[e + 8], 8);
                memcpy(&z, &t[e + 16], 8);
                memcpy(&l, &t[e + 28], 4);
                need = std::max(need, h[9] + o + z);
                e += 0x20 + ((l + 3ull) & ~3ull);
            }
        }
        const uint64_t before = 4 * kPart;
        const int n = need ? (int)((need + kPart - 1) / kPart) : 5;
        // Partida de otra manera, pero entera: el juego la lee igual.
        uint64_t sum = 0;
        int k = 0;
        for (uint64_t z; k < 64 && (z = size_of(dir + img + std::to_string(k))); k++) sum += z;
        if (need && sum >= need) for (int i = 0; i < k; i++) add(img + std::to_string(i));
        else for (int i = 0; i < n; i++) add(img + std::to_string(i), i + 1 < n ? kPart : need ? need - (uint64_t)(n - 1) * kPart : least > before ? least - before : 1);
    }
    add("shaders.pack", 1u << 20);
    v.back().extra = true; // la receta de rapidos.bin tiene todos los del juego
    // Los videos son opcionales: solo se avisa si están a medias.
    if (size_of(dir + "movies.pack")) add("movies.pack");
    return v;
}
size_t left(const std::vector<Piece>& v) {
    return std::count_if(v.begin(), v.end(), [](const Piece& p) { return p.state == Bad || (p.state == Missing && !p.extra); });
}
} // namespace files
