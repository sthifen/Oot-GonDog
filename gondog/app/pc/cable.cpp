// La copia de trabajo. Al conectar la Switch se trae lo pequeño y de lo grande solo se anota cuánto pesa: cada trozo llega
// cuando alguien lo pide (cable::need). Cuando la app no está haciendo nada, se compara con lo que había y se pasa lo que
// cambió. Si se corta a la mitad queda anotado y sigue al volver a conectar.
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#elif defined(__linux__)
#include <linux/fs.h>
#include <sys/ioctl.h>
#endif

#include "core.hpp"
#include "json.hpp"
#include "language.hpp"
#include "pc.hpp"
#include "cable.hpp"

#ifndef O_BINARY
#define O_BINARY 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
using json = nlohmann::json;
namespace cable {
namespace {
constexpr uint64_t B = 1u << 20; // trozo
constexpr uint64_t kChico = 256u << 10;
struct Arch {
    uint64_t size = 0;    // en la consola
    uint64_t ls = 0;      // aquí, sin cambios
    int64_t mt = 0;
    std::vector<bool> tiene; // vacío = entero
    bool entero = false;
};
std::recursive_mutex mu;
std::unique_ptr<remoto::Consola> C;
std::map<std::string, Arch> A;
Modo M = Nada;
std::string raiz_, orig_, instalar_cnmt;
std::set<std::string> hechas; // carpetas que ya se sabe que están en la consola
Inst inst_;
std::atomic<uint64_t> leido_{0};
std::atomic<bool> viva_{false};
std::atomic<bool> paciente_{false}, esperando_{false};
std::atomic<int64_t> mirada_{0};

int64_t ahora() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct Est { bool hay = false, dir = false; uint64_t size = 0; int64_t mt = 0; };
Est est(const std::string& p) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(p.c_str(), GetFileExInfoStandard, &d)) return {};
    return {true, (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0, (uint64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow, (int64_t)((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime)};
#else
    struct stat s;
    if (stat(p.c_str(), &s)) return {};
    return {true, S_ISDIR(s.st_mode), (uint64_t)s.st_size, (int64_t)s.st_mtim.tv_sec * 1000000000 + s.st_mtim.tv_nsec};
#endif
}
bool hueco(const std::string& p, uint64_t n) { // un archivo de ese tamaño que todavía no ocupa nada
#ifdef _WIN32
    HANDLE h = CreateFileA(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD k;
    DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &k, nullptr);
    LARGE_INTEGER z;
    z.QuadPart = n;
    const bool ok = SetFilePointerEx(h, z, nullptr, FILE_BEGIN) && SetEndOfFile(h);
    CloseHandle(h);
    return ok;
#else
    const int f = open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (f < 0) return false;
    const bool ok = !ftruncate(f, n);
    close(f);
    return ok;
#endif
}
// El mismo contenido sin copiarlo, donde el disco sabe hacerlo (Btrfs, XFS).
bool clona(const std::string& de, const std::string& a) {
#if defined(__linux__) && defined(FICLONE)
    const int i = open(de.c_str(), O_RDONLY | O_CLOEXEC), o = i < 0 ? -1 : open(a.c_str(), O_WRONLY | O_CLOEXEC);
    const bool ok = o >= 0 && !ioctl(o, FICLONE, i);
    if (i >= 0) close(i);
    if (o >= 0) close(o);
    return ok;
#else
    (void)de; (void)a;
    return false;
#endif
}
void borra_todo(const std::string& d, const std::set<std::string>& menos = {}) {
    std::vector<std::string> v;
    if (DIR* q = opendir(d.c_str())) {
        while (dirent* e = readdir(q)) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) v.push_back(d + "/" + e->d_name);
        closedir(q);
    }
    for (auto& p : v) {
        if (menos.count(p)) continue;
        if (est(p).dir) { borra_todo(p, menos); rmdir(p.c_str()); }
        else unlink(p.c_str());
    }
}
std::string madre(const std::string& p) { const size_t k = p.rfind('/'); return k == std::string::npos ? "" : p.substr(0, k); }
std::string nombre_de(const std::string& p) { return p.substr(p.rfind('/') + 1); }
bool acaba(const std::string& s, const char* e) { const size_t n = strlen(e); return s.size() >= n && !s.compare(s.size() - n, n, e); }

constexpr const char* kEstado = "cable.json";
constexpr const char* kNsp = "instalar/GonDog-Zelda.nsp";
bool pend_ = false; // lo último que se guardó: quedó algo por pasar
void guarda(bool pendiente) {
    pend_ = pendiente;
    json a = json::object();
    for (auto& [p, x] : A) {
        std::string t;
        if (!x.entero) for (bool b : x.tiene) t += b ? '1' : '0';
        a[p] = {x.size, x.ls, x.mt, x.entero, t};
    }
    const std::string s = json{{"consola", C ? C->id : ""}, {"pendiente", pendiente}, {"instalar", instalar_cnmt}, {"originales", orig_}, {"archivos", a}}.dump(-1, ' ', false, json::error_handler_t::replace);
    core::write_file(kEstado, core::Bytes(s.begin(), s.end()));
}
bool carga(json& j) {
    core::Bytes b;
    if (!core::read_file(kEstado, b)) return false;
    j = json::parse(b.begin(), b.end(), nullptr, false);
    return j.is_object() && j.contains("archivos") && j["archivos"].is_object();
}

// Lo que no se pasa: restos de trabajo y lo que solo sirve aquí.
bool mio(const std::string& p) {
    const std::string n = nombre_de(p);
    for (const char* e : {".tmp", ".nuevo", ".parte", ".id", ".jrn"}) if (acaba(n, e)) return true;
    for (const char* d : {"switch/gondog/fotos/", "switch/gondog/recibido/", "switch/gondog/reportes/"}) if (!p.compare(0, strlen(d), d)) return true;
    return n == "rapidos-avance.bin" || n == "pasos.txt" || n == "pasos-anterior.txt" || n == "pendiente.json" || n == "language.txt";
}
bool parte_del_juego(const std::string& p) { return p.find("/romfs.o2n-image/") != std::string::npos; }

void anota(const std::string& p, Arch& x) { const Est e = est(p); x.ls = e.size; x.mt = e.mt; }
bool sucio(const std::string& p, const Arch& x) { const Est e = est(p); return !e.hay || e.size != x.ls || e.mt != x.mt; }

bool lee_de(const std::string& p, uint64_t off, void* b, size_t n) {
    if (!orig_.empty() && parte_del_juego(p)) {
        FILE* f = fopen((orig_ + "/" + nombre_de(p)).c_str(), "rb");
        if (!f) return false;
        const bool ok = !fseeko(f, off, SEEK_SET) && fread(b, 1, n, f) == n;
        fclose(f);
        return ok;
    }
    if (!C || !C->lee(p, off, b, n)) { mirada_ = 0; return false; }
    leido_ += n;
    return true;
}
// Falló algo con la consola. true = otra vez: o volvió el cable, o nunca se fue (eso, solo un par de veces).
bool otra_vez(int& veces, const std::atomic<bool>* para) {
    if (!C) return false;
    if (C->viva()) return ++veces < 3;
    viva_ = false;
    mirada_ = ahora();
    if (!para && !paciente_) return false;
    esperando_ = true;
    bool ok = false;
    for (int i = 1; !ok && !(para && *para) && (para || paciente_); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (i % 15) continue;
        ok = C->viva();
        if (!ok) if (auto n = remoto::busca(); n && n->id == C->id) { C = std::move(n); ok = true; }
    }
    esperando_ = false;
    viva_ = ok;
    mirada_ = ahora();
    return ok;
}
bool trae(const std::string& p, Arch& x, uint64_t off, uint64_t n, const std::atomic<bool>* para = nullptr) {
    if (x.entero || !n) return true;
    if (off >= x.size) return true;
    n = std::min(n, x.size - off);
    if (x.tiene.empty()) x.tiene.assign((x.size + B - 1) / B, false);
    const uint64_t a = off / B, z = (off + n - 1) / B;
    bool falta = false;
    for (uint64_t i = a; i <= z && !falta; i++) falta = !x.tiene[i];
    if (!falta) return true;
    const bool limpio = !sucio(p, x);
    const int f = open(p.c_str(), O_RDWR | O_BINARY | O_CLOEXEC);
    if (f < 0) return false;
    std::vector<uint8_t> b;
    bool ok = true;
    int veces = 0;
    for (uint64_t i = a; i <= z && ok;) {
        if (para && *para) { ok = false; break; }
        if (x.tiene[i]) { i++; continue; }
        uint64_t k = i + 1;
        while (k <= z && k - i < 8 && !x.tiene[k]) k++;
        b.resize(std::min(k * B, x.size) - i * B);
        while (!(ok = lee_de(p, i * B, b.data(), b.size())) && orig_.empty() && otra_vez(veces, para)) {}
        ok = ok && pwrite(f, b.data(), b.size(), i * B) == (long long)b.size();
        for (; ok && i < k; i++) x.tiene[i] = true;
    }
    close(f);
    if (limpio) anota(p, x);
    if (ok && std::all_of(x.tiene.begin(), x.tiene.end(), [](bool t) { return t; })) { x.entero = true; x.tiene.clear(); }
    if (ok && pend_) guarda(true); // antes de que nadie lo cambie: si se cierra de golpe, un trozo cambiado no se vuelve a traer
    return ok;
}

// ── Traer lo pequeño ──
bool recorre(const std::string& d, const Di& di, const std::atomic<bool>& para, int hondo = 0) {
    std::vector<remoto::Ent> v;
    if (!C->lista(d, v)) return false;
    core::make_dirs(d);
    for (auto& e : v) {
        if (para) return false;
        const std::string p = d + "/" + e.name;
        if (e.dir) {
            if (hondo < 12 && p != "switch/gondog/fotos" && p != "switch/gondog/recibido" && !recorre(p, di, para, hondo + 1)) return false;
            continue;
        }
        if (acaba(p, ".nro") || (mio(p) && est(p).hay)) continue; // la app de la consola no hace falta; lo de aquí sigue aquí
        Arch x;
        x.size = e.size;
        if (!hueco(p, e.size)) return false;
        x.entero = !e.size;
        anota(p, x);
        if (e.size && (e.size <= kChico || e.name.compare(0, 12, "texture-diet") == 0) && !trae(p, x, 0, e.size)) return false;
        A[p] = x;
    }
    return true;
}
bool es_nuestro(const std::vector<uint8_t>& b) {
    std::string s(b.begin(), b.end());
    for (size_t p = 0; p < s.size();) {
        const size_t q = std::min(s.find('\n', p), s.size());
        const std::string l = s.substr(p, q - p);
        p = q + 1;
        const size_t i = l.find_first_not_of(" \t"), eq = l.find('=');
        if (i == std::string::npos || eq == std::string::npos || l.compare(i, 8, "title_id")) continue;
        return strtoull(l.c_str() + eq + 1, nullptr, 0) == core::kTitleId;
    }
    return false;
}
void mira_instalado() {
    inst_ = {};
    std::string p;
    uint64_t size = 0;
    if (!C->instalado(p, size)) return;
    if (p.empty()) { inst_.sabe = true; return; }
    std::vector<uint8_t> h(std::min<uint64_t>(size, 16u << 10));
    if (!C->lee_inst(p, 0, h.data(), h.size(), size) || h.size() < 16 || memcmp(h.data(), "PFS0", 4)) return;
    uint32_t n, t;
    memcpy(&n, &h[4], 4);
    memcpy(&t, &h[8], 4);
    if (n > 256 || 16 + 24ull * n + t > h.size()) return;
    const std::string s((const char*)&h[16 + 24 * n], t);
    const size_t k = s.find(".cnmt.nca");
    if (k == std::string::npos || k < 32) return;
    inst_ = {true, s.substr(k - 32, 32), size};
}
} // namespace

Modo modo() { return M; }
std::string nombre() { return raiz_; }
void paciencia(bool si) { paciente_ = si; }
bool esperando() { return esperando_; }
uint64_t leido() { return leido_; }
Inst instalado() { std::lock_guard<std::recursive_mutex> l(mu); Inst i = inst_; if (!instalar_cnmt.empty()) { i.sabe = true; i.cnmt = instalar_cnmt; i.size = 0; } return i; }

bool need(const std::string& p, uint64_t off, uint64_t n) {
    if (M != Switch) return true;
    std::lock_guard<std::recursive_mutex> l(mu);
    auto i = A.find(p);
    return i == A.end() || trae(p, i->second, off, n);
}
bool need(const std::string& p) {
    if (M != Switch) return true;
    std::lock_guard<std::recursive_mutex> l(mu);
    auto i = A.find(p);
    if (i == A.end() || i->second.entero) return true;
    Arch& x = i->second;
    // Entero y grande: de una sola vez va más rápido que por trozos.
    if (x.size > (16u << 20) && x.tiene.empty() && C && !(parte_del_juego(p) && !orig_.empty()) && !sucio(p, x)) {
        const std::string t = p + ".parte";
        if (C->trae(p, t, x.size, [&](uint64_t) { return true; }) && est(t).size == x.size) {
            unlink(p.c_str());
            if (rename(t.c_str(), p.c_str())) return false;
            x.entero = true;
            leido_ += x.size;
            anota(p, x);
            if (pend_) guarda(true);
            return true;
        }
        unlink(t.c_str());
    }
    return trae(p, x, 0, x.size);
}

bool quedo_algo(std::string& id) { // la carpeta de trabajo es una por consola; se mira la última
    json j;
    if (!carga(j) || !j.value("pendiente", false)) return false;
    id = j.value("consola", "");
    return true;
}

bool abre(std::unique_ptr<remoto::Consola> c, const Di& di, const std::atomic<bool>& para, std::string& err) {
    std::lock_guard<std::recursive_mutex> l(mu);
    const char* malo = tr_ui("Se cortó la conexión. Revisa el cable y que DBI siga abierto.", "The connection was lost. Check the cable and that DBI is still open.");
    std::string dir;
    for (char ch : c->id) dir += isalnum((unsigned char)ch) ? ch : '_';
    const std::string base = gdpc::casa() + "/" + dir;
    core::make_dirs(base);
    if (chdir(base.c_str())) { err = tr_ui("No se pudo escribir en la carpeta de GonDog.", "Could not write to GonDog’s folder."); return false; }
    C = std::move(c);
    M = Switch;
    viva_ = true;
    mirada_ = ahora();
    raiz_ = "Switch";
    A.clear();
    hechas.clear();
    instalar_cnmt.clear();
    orig_.clear();
    json j;
    if (carga(j) && j.value("pendiente", false)) { // lo de la otra vez quedó a medias: se sigue desde ahí
        for (auto& [p, v] : j["archivos"].items()) {
            if (!v.is_array() || v.size() != 5) continue;
            Arch x;
            x.size = v[0]; x.ls = v[1]; x.mt = v[2]; x.entero = v[3];
            for (char ch : v[4].get<std::string>()) x.tiene.push_back(ch == '1');
            A[p] = x;
        }
        instalar_cnmt = j.value("instalar", "");
        orig_ = j.value("originales", "");
        di(tr_ui("Mirando qué tienes…", "Checking what you have…"));
        mira_instalado();
        return true;
    }
    // Se empieza de cero, menos el avance de los shaders y las fotos de los mods.
    borra_todo("switch", {"switch/gondog/rapidos-avance.bin", "switch/gondog/fotos", "switch/gondog/language.txt"});
    borra_todo("atmosphere");
    unlink(kEstado);
    unlink(kNsp);
    di(tr_ui("Leyendo los ajustes…", "Reading your settings…"));
    std::vector<remoto::Ent> v, g;
    if (!C->lista("switch", v)) { err = malo; return false; }
    core::make_dirs("switch/gondog");
    std::string juego = "oot-test";
    bool hay = false;
    for (auto& e : v) hay = hay || (e.dir && e.name == "ounce2nx");
    std::vector<remoto::Ent> o;
    bool juegos = false;
    if (hay && C->lista("switch/ounce2nx", o)) for (auto& e : o) juegos = juegos || (e.dir && e.name == "games");
    bool esta = false;
    if (juegos && C->lista("switch/ounce2nx/games", g)) {
        for (auto& e : g) {
            if (!e.dir) continue;
            esta = esta || e.name == juego;
            std::vector<remoto::Ent> w;
            if (!C->lista("switch/ounce2nx/games/" + e.name, w)) continue;
            for (auto& x : w) {
                if (x.name != "game.ini" || x.size > (4u << 20) || !x.size) continue;
                std::vector<uint8_t> b(x.size);
                if (C->lee("switch/ounce2nx/games/" + e.name + "/game.ini", 0, b.data(), b.size()) && es_nuestro(b)) { juego = e.name; esta = true; goto listo; }
            }
        }
    }
listo:
    core::make_dirs("switch/ounce2nx/games");
    for (auto& e : v) if (e.dir && e.name == "gondog" && !recorre("switch/gondog", di, para)) { err = para ? "" : malo; return false; }
    di(tr_ui("Mirando los archivos del juego…", "Checking the game files…"));
    if (esta && !recorre("switch/ounce2nx/games/" + juego, di, para)) { err = para ? "" : malo; return false; }
    // Los informes de cierre de este juego, para Reportar.
    std::vector<remoto::Ent> r, q;
    bool atm = false, cr = false;
    if (C->lista("", r)) for (auto& e : r) atm = atm || (e.dir && e.name == "atmosphere");
    if (atm && C->lista("atmosphere", q)) for (auto& e : q) cr = cr || (e.dir && e.name == "crash_reports");
    q.clear();
    if (cr && C->lista("atmosphere/crash_reports", q)) {
        core::make_dirs("atmosphere/crash_reports");
        for (auto& e : q) {
            std::string n = e.name;
            for (auto& ch : n) ch = tolower((unsigned char)ch);
            if (e.dir || n.find("_01003b3f305ea000.log") == std::string::npos) continue;
            const std::string p = "atmosphere/crash_reports/" + e.name;
            Arch x;
            x.size = e.size;
            x.entero = !e.size;
            if (hueco(p, e.size)) { anota(p, x); A[p] = x; }
        }
    }
    di(tr_ui("Mirando qué versión tienes…", "Checking which version you have…"));
    mira_instalado();
    guarda(false);
    return true;
}

bool usa_tarjeta(const std::string& raiz, std::string& err) {
    std::lock_guard<std::recursive_mutex> l(mu);
    const Est e = est(raiz + "/switch");
    if (!e.dir) { err = tr_ui("Ahí no está la tarjeta de tu Switch: elige la unidad que tiene la carpeta «switch».", "That is not your Switch’s SD card: choose the drive with the “switch” folder."); return false; }
    if (chdir(raiz.c_str())) { err = tr_ui("No se pudo abrir esa carpeta.", "Could not open that folder."); return false; }
    core::make_dirs("switch/gondog");
    core::Bytes b = {'1'};
    if (!core::write_file("switch/gondog/prueba.tmp", b)) { err = tr_ui("La tarjeta no deja escribir.", "The card is read-only."); return false; }
    unlink("switch/gondog/prueba.tmp");
    M = Tarjeta;
    raiz_ = raiz;
    viva_ = true;
    return true;
}

bool conectada() {
    if (M != Switch) return M == Tarjeta;
    static std::atomic<bool> mirando{false};
    if (ahora() - mirada_ > 3000 && !mirando.exchange(true)) {
        std::thread([] { // preguntarle a una consola que se fue puede tardar
            if (mu.try_lock()) {
                bool v = C && C->viva();
                if (!v) if (auto n = remoto::busca(); n && C && n->id == C->id) { C = std::move(n); v = true; }
                viva_ = v;
                mu.unlock();
            }
            mirada_ = ahora();
            mirando = false;
        }).detach();
    }
    return viva_;
}

bool originales(const std::string& dir, std::string& err) {
    std::lock_guard<std::recursive_mutex> l(mu);
    std::string d = dir;
    for (const char* s : {"", "/romfs.o2n-image", "/romfs", "/updates/131072/romfs.o2n-image"}) if (est(dir + s + "/0").size) { d = dir + s; break; }
    int n = 0;
    std::vector<uint8_t> a(64u << 10), b(a.size());
    for (auto& [p, x] : A) {
        if (!parte_del_juego(p)) continue;
        const std::string o = d + "/" + nombre_de(p);
        if (est(o).size != x.size) { err = tr_ui("Esa carpeta no es la de tu juego: el archivo ", "That folder is not your game’s: file ") + nombre_de(p) + tr_ui(" pesa distinto.", " has a different size."); return false; }
        FILE* f = fopen(o.c_str(), "rb");
        if (!f) return false;
        bool ok = true;
        for (int k = 0; ok && k < 12; k++) { // los mismos datos que en la consola: se comparan unos cuantos lugares
            const uint64_t at = std::min(x.size - std::min<uint64_t>(x.size, a.size()), x.size / 12 * k + 0x1234);
            ok = !fseeko(f, at, SEEK_SET) && fread(a.data(), 1, a.size(), f) == a.size() && C && C->lee(p, at, b.data(), b.size()) && a == b;
        }
        fclose(f);
        if (!ok) { err = tr_ui("Esa carpeta no es igual a lo que tiene la consola.", "That folder doesn’t match what’s on the console."); return false; }
        n++;
    }
    if (!n) { err = tr_ui("Elige la carpeta donde están los archivos 0, 1, 2, 3 y 4.", "Choose the folder with files 0, 1, 2, 3 and 4."); return false; }
    orig_ = d;
    for (auto& [p, x] : A)
        if (parte_del_juego(p) && !x.entero && !sucio(p, x) && clona(d + "/" + nombre_de(p), p)) { x.entero = true; x.tiene.clear(); anota(p, x); }
    return true;
}
std::string originales() { return orig_; }
bool cabe_aqui(uint64_t& hacen, uint64_t& hay) {
    std::lock_guard<std::recursive_mutex> l(mu);
    hacen = 1000u << 20;
    for (auto& [p, x] : A) if (parte_del_juego(p) && !x.entero) hacen += x.size;
    std::error_code e;
    const auto s = std::filesystem::space(".", e);
    hay = e ? UINT64_MAX : s.available;
    if (const char* v = getenv("GONDOG_DISCO")) hay = (uint64_t)(atof(v) * 1e9); // para probar
    return M != Switch || hay >= hacen;
}
namespace {
// Lo grande que ya está en la consola no hace falta aquí: son 18 GB.
void suelta() {
    for (auto& [p, x] : A) {
        if (!parte_del_juego(p) || sucio(p, x) || (!x.entero && x.tiene.empty())) continue;
        if (!hueco(p, x.size)) continue;
        x.entero = false;
        x.tiene.clear();
        anota(p, x);
    }
}
} // namespace
uint64_t libre() { std::lock_guard<std::recursive_mutex> l(mu); return M == Switch && C ? C->libre() : UINT64_MAX; }

// ── Pasar lo que cambió ──
namespace {
struct Cambio { std::string p; uint64_t size; bool borrar; int orden; };
int orden(const std::string& p) {
    const std::string n = nombre_de(p);
    if (parte_del_juego(p)) return 1;
    if (acaba(n, ".pack") || acaba(n, ".prekey") || acaba(n, ".bin")) return 2;
    if (n == "game.ini" || n == "settings.ini" || n == "menu.txt" || n == "menu-dock.txt") return 5; // el juego se guía por ellos: al final
    if (n == "estado.json") return 6;
    return 3;
}
void busca_aqui(const std::string& d, std::vector<Cambio>& v) {
    DIR* q = opendir(d.c_str());
    if (!q) return;
    while (dirent* e = readdir(q)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const std::string p = d + "/" + e->d_name;
        const Est s = est(p);
        if (s.dir) { busca_aqui(p, v); continue; }
        if (!s.hay || mio(p)) continue;
        auto i = A.find(p);
        if (i == A.end() || s.size != i->second.ls || s.mt != i->second.mt) v.push_back({p, s.size, false, orden(p)});
    }
    closedir(q);
}
std::vector<Cambio> cambios() {
    std::vector<Cambio> v;
    busca_aqui("switch", v);
    // Comprimir se dejó a la mitad: así el juego no abre. La consola se queda como estaba hasta que se termine aquí.
    for (auto& c : std::vector<Cambio>(v)) {
        if (nombre_de(c.p) != "texture-diet.list" || A.count(c.p)) continue;
        v.erase(std::remove_if(v.begin(), v.end(), [&](const Cambio& x) { return parte_del_juego(x.p) || x.p == c.p; }), v.end());
    }
    for (auto& [p, x] : A) if (!p.compare(0, 7, "switch/") && !est(p).hay) v.push_back({p, 0, true, 0});
    std::sort(v.begin(), v.end(), [](const Cambio& a, const Cambio& b) { return a.orden != b.orden ? a.orden < b.orden : a.p < b.p; });
    return v;
}
std::string pesa(uint64_t n) {
    char t[32];
    if (n >= 1000000000) snprintf(t, sizeof(t), "%.1f GB", n / 1e9);
    else snprintf(t, sizeof(t), "%d MB", (int)(n / 1000000));
    if (!gd_en) std::replace(t, t + strlen(t), '.', ',');
    return t;
}
} // namespace

uint64_t por_pasar(int* cuantos) {
    if (cuantos) *cuantos = 0;
    if (M != Switch) return 0;
    std::unique_lock<std::recursive_mutex> l(mu, std::try_to_lock);
    if (!l) { if (cuantos) *cuantos = -1; return 0; } // se está hablando con la consola: luego
    uint64_t t = 0;
    int k = 0;
    for (auto& c : cambios()) { t += c.size; k++; }
    if (!instalar_cnmt.empty()) { t += est(kNsp).size; k++; }
    if (cuantos) *cuantos = k;
    return t;
}

bool pasa(const Di& di, const std::atomic<bool>& para, std::string& err) {
    if (M != Switch) return true;
    std::lock_guard<std::recursive_mutex> l(mu);
    std::vector<Cambio> v = cambios();
    const bool nsp = !instalar_cnmt.empty();
    if (v.empty() && !nsp) return true;
    guarda(true);
    const char* corte = tr_ui("Se cortó la conexión con la Switch. Lo hecho está guardado en esta PC: vuelve a conectarla con DBI abierto y GonDog sigue.", "The connection to your Switch was lost. Your work is saved on this computer: reconnect it with DBI open and GonDog will continue.");
    if (!C) { err = corte; return false; }
    const char* suelto = tr_ui("Se soltó el cable. Vuelve a conectarlo con DBI abierto: sigue solo.", "The cable came loose. Reconnect it with DBI open: it continues by itself.");
    auto insiste = [&](auto f) {
        for (int veces = 0; !f();) {
            if (para) return false;
            if (!C->viva()) di(suelto);
            if (!otra_vez(veces, &para)) return false;
            di(tr_ui("Pasando a la Switch…", "Copying to your Switch…"));
        }
        return true;
    };
    if (!insiste([&] { return C->viva(); })) { err = corte; return false; }
    uint64_t total = nsp ? est(kNsp).size : 0, van = 0;
    for (auto& c : v) total += c.size;
    // ¿Cabe? Lo que se cambia deja libre lo suyo.
    const uint64_t hay = C->libre();
    if (hay != UINT64_MAX) {
        int64_t mas = 0;
        for (auto& c : v) { auto i = A.find(c.p); mas += (int64_t)c.size - (i == A.end() ? 0 : (int64_t)i->second.size); }
        if (mas > 0 && (uint64_t)mas + (40u << 20) > hay) { err = tr_ui("No cabe en la tarjeta: hacen falta ", "Not enough space on the card: it needs ") + pesa(mas) + tr_ui(" y quedan ", " and has ") + pesa(hay) + tr_ui(". Libera espacio y GonDog sigue donde iba.", ". Free up some space and GonDog will continue."); return false; }
    }
    const int64_t t0 = ahora();
    auto va = [&](uint64_t n) {
        static int64_t dicho = 0;
        const int64_t t = ahora();
        if (t - dicho > 400 && total > (4u << 20)) {
            dicho = t;
            const uint64_t h = van + n;
            const double s = (t - t0) / 1000.0, vel = s > 1 ? h / s : 0;
            std::string m = tr_ui("Pasando a la Switch: ", "Copying to your Switch: ") + std::to_string(h * 100 / std::max<uint64_t>(total, 1)) + tr_ui(" % de ", "% of ") + pesa(total);
            if (vel > 1e5 && s > 4) { const int q = (int)((total - h) / vel); m += q >= 90 ? tr_ui(", faltan unos ", ", about ") + std::to_string((q + 59) / 60) + tr_ui(" min", " min left") : tr_ui(", ya casi", ", almost done"); }
            di(m);
        }
        return !para;
    };
    di(tr_ui("Pasando a la Switch…", "Copying to your Switch…"));
    bool puesto = !nsp;
    auto instala = [&] {
        puesto = true;
        di(tr_ui("Instalando Zelda en la Switch…", "Installing Zelda on your Switch…"));
        const char* const de_siempre = suelto;
        suelto = tr_ui("DBI se cerró al instalar: pasa si lo abriste con el icono de Zelda. Ábrelo otra vez y sigue solo.", "DBI closed during the install: that happens if you opened it from Zelda’s icon. Open it again and it continues.");
        bool otra = false;
        if (!insiste([&] {
                if (otra) { // ¿alcanzó a quedar?
                    mira_instalado();
                    if (inst_.sabe && inst_.cnmt == instalar_cnmt && inst_.size == est(kNsp).size) return true;
                }
                otra = true;
                if (!C->instala(kNsp, va)) return false;
                for (int i = 0; i < 20; i++) { // se lee de vuelta: es la que quedó
                    mira_instalado();
                    if (!inst_.sabe || inst_.cnmt == instalar_cnmt) break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                }
                if (!inst_.sabe) std::this_thread::sleep_for(std::chrono::seconds(2));
                return C->viva(); // si se soltó justo al final no se sabe cómo quedó
            })) { if (para || !C->viva()) { err = para ? "" : corte; return false; } err = tr_ui("No se pudo instalar. Mira si DBI muestra un aviso en la consola.", "The installation failed. Check whether DBI shows a message on the console."); return false; }
        suelto = de_siempre;
        van += est(kNsp).size;
        if (inst_.sabe && inst_.cnmt != instalar_cnmt) { err = tr_ui("DBI no terminó de instalar Zelda. Mira la consola y vuelve a intentarlo.", "DBI did not finish installing Zelda. Check the console and try again."); return false; }
        if (!inst_.sabe) inst_ = {true, instalar_cnmt, est(kNsp).size};
        instalar_cnmt.clear();
        unlink(kNsp);
        guarda(true);
        return true;
    };
    for (auto& c : v) {
        if (para) { err = ""; return false; }
        if (!puesto && c.orden >= 5 && !instala()) return false;
        if (c.borrar) {
            if (!insiste([&] { return C->borra(c.p); })) { err = corte; return false; }
            A.erase(c.p);
            continue;
        }
        if (auto i = A.find(c.p); i != A.end() && !i->second.entero && est(c.p).size == i->second.size && !trae(c.p, i->second, 0, i->second.size, &para)) { err = para ? "" : corte; return false; } // los trozos que nadie pidió
        std::vector<std::string> d;
        for (std::string m = madre(c.p); !m.empty() && m != "switch"; m = madre(m)) d.push_back(m);
        for (auto i = d.rbegin(); i != d.rend(); ++i) if (!hechas.count(*i)) { if (!insiste([&] { return C->carpeta(*i); })) { err = corte; return false; } hechas.insert(*i); }
        const Est antes = est(c.p);
        const bool ok = insiste([&] { return C->pone(c.p, c.p, c.size, va); });
        if (!ok) { err = para ? "" : C->viva() ? tr_ui("No se pudo copiar ", "Could not copy ") + nombre_de(c.p) + tr_ui(". Cierra Zelda si está abierto y vuelve a intentarlo.", ". Close Zelda if it is open and try again.") : corte; mirada_ = 0; return false; }
        Arch x;
        x.size = x.ls = antes.size;
        x.mt = antes.mt;
        x.entero = true;
        A[c.p] = x;
        van += c.size;
        if (c.size > (8u << 20)) guarda(true);
    }
    if (!puesto && !instala()) return false;
    if (std::any_of(v.begin(), v.end(), [](const Cambio& c) { return parte_del_juego(c.p); })) { orig_.clear(); suelta(); } // la consola ya no es como la carpeta original
    guarda(false);
    return true;
}

void cierra() {
    std::unique_lock<std::recursive_mutex> l(mu, std::try_to_lock);
    if (!l || M != Switch) return;
    bool media = false; // comprimir a la mitad: se sigue desde ahí
    for (auto& [p, x] : A) media = media || (parte_del_juego(p) && est(madre(madre(madre(madre(p)))) + "/texture-diet.list").hay && sucio(p, x));
    if (media || !cambios().empty() || !instalar_cnmt.empty()) guarda(true);
    else { suelta(); guarda(false); }
}
bool lee_instalado(std::vector<uint8_t>& nsp) {
    std::lock_guard<std::recursive_mutex> l(mu);
    std::string p;
    uint64_t size;
    if (!instalar_cnmt.empty()) return core::read_file(kNsp, nsp);
    if (!C || !C->instalado(p, size) || p.empty() || size > (64u << 20)) return false;
    nsp.resize(size);
    return C->lee_inst(p, 0, nsp.data(), size, size);
}
bool encola(const std::vector<uint8_t>& nsp, const std::string& cnmt, std::string& err) {
    std::lock_guard<std::recursive_mutex> l(mu);
    if (M == Tarjeta) {
        if (!core::write_file(por_instalar(), nsp)) { err = tr_ui("No se pudo escribir en la tarjeta.", "Could not write to the card."); return false; }
        return true;
    }
    core::make_dirs("instalar");
    if (!core::write_file(kNsp, nsp)) { err = tr_ui("No se pudo escribir en la carpeta de GonDog.", "Could not write to GonDog’s folder."); return false; }
    instalar_cnmt = cnmt;
    return true;
}
std::string por_instalar() { return "GonDog-Zelda.nsp"; }
} // namespace cable
