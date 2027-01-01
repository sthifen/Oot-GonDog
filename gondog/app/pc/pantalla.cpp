#include "pantalla.hpp"

#include <SDL.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <chrono>
#include <deque>
#include <mutex>
#include <set>
#include <thread>

#include "archive.h"
#include "archive_entry.h"
#include "files.hpp"
#include "icons.hpp"
#include "pc.hpp"

#ifndef O_BINARY
#define O_BINARY 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
using ui::T;
Screen* make_home_screen();
namespace title { bool working(); }

namespace gdpc {
std::atomic<int> ocupado{0};
namespace {
float espera = 0, mira = 0;
int quedan = 0;
uint64_t pesan = 0;
std::string tam(uint64_t n) {
    char t[32];
    if (n >= 1000000000) snprintf(t, sizeof(t), "%.1f GB", n / 1e9);
    else snprintf(t, sizeof(t), "%d MB", (int)std::max<uint64_t>(1, n / 1000000));
    if (!gd_en) std::replace(t, t + strlen(t), '.', ',');
    return t;
}
}
static bool luego = false;
static std::function<void()> despues;
static bool ya_dicho() { if (!despues) return false; auto f = std::move(despues); despues = nullptr; f(); return true; }
static void pasa() {
    auto err = std::make_shared<std::string>();
    auto ok = std::make_shared<bool>(false);
    const bool grande = pesan > (4u << 20);
    title::begin_work();
    app::run_busy(tr_ui("Pasando a la Switch…", "Copying to your Switch…"), [=](const std::atomic<bool>& c) {
        app::set_cancelable(true);
        *ok = cable::pasa([](const std::string& s) { app::set_busy_msg(s); }, c, *err);
    }, [=] {
        title::end_work();
        mira = app::time() + 0.2f;
        if (*ok) { quedan = 0; if (!ya_dicho() && grande) app::toast(tr_ui("Ya quedó todo en la Switch", "Everything is on your Switch")); return; }
        despues = nullptr;
        espera = app::time() + 1e9f; // hasta que la persona diga, o se vuelva a conectar
        luego = true;
        app::dialog(err->empty() ? tr_ui("Falta pasarlo a la Switch", "Not on your Switch yet") : tr_ui("No se pudo pasar", "Could not copy"), err->empty() ? tr_ui("Lo hecho está guardado en esta PC. No abras Zelda hasta terminar de pasarlo.", "Your work is saved on this computer. Don’t open Zelda until it’s copied.") : *err, {tr_ui("Luego", "Later"), tr_ui("Seguir", "Continue")}, [](int b) { if (b == 1) { espera = 0; luego = false; } else espera = app::time() + 60; });
    });
}
void tick() {
    const float t = app::time();
    if (cable::modo() != cable::Switch && ya_dicho()) return;
    if (cable::modo() != cable::Switch || ocupado || title::working() || t < mira) return;
    mira = t + 1;
    pesan = cable::por_pasar(&quedan);
    const bool hay = cable::conectada();
    luego = false;
    if (!quedan && ya_dicho()) return;
    if (quedan > 0 && (hay || despues) && t >= espera) pasa();
}
void al_pasar(std::function<void()> f) { despues = std::move(f); espera = mira = 0; }
void insiste() { espera = mira = 0; luego = false; }
bool falta() { return cable::modo() == cable::Switch && quedan > 0; }
bool pasa_ya() {
    if (cable::modo() != cable::Switch || luego) { luego = false; return true; }
    pesan = cable::por_pasar(&quedan);
    if (!quedan) return true;
    if (quedan < 0) return false; // en un momento
    pasa(); // si no hay cable lo dice, y queda para cuando vuelva
    return false;
}
bool espanol() {
    SDL_Locale* l = SDL_GetPreferredLocales();
    const bool es = l && l[0].language && !strncmp(l[0].language, "es", 2);
    SDL_free(l);
    return es;
}
void estado() {
    if (cable::modo() == cable::Nada) return;
    const bool sw = cable::modo() == cable::Switch, hay = cable::conectada();
    static bool antes = true;
    if (hay && !antes) espera = 0; // volvió el cable: sigue solo
    antes = hay;
    static float visto = -9;
    if (sw && !hay && app::time() > visto + 1) { visto = app::time(); pesan = cable::por_pasar(&quedan); }
    const std::string s = !sw ? tr_ui("En la tarjeta SD", "On the SD card") : hay ? tr_ui("Switch conectada", "Switch connected") : quedan > 0 ? tr_ui("Sin cable. Faltan ", "No cable. Left: ") + tam(pesan) : tr_ui("Switch sin conexión", "Switch not connected");
    rd::circle(54, 658, 5, hay ? rd::hex(0x4C7A2A) : rd::hex(0x8C1D12));
    rd::text(s, 66, 648, 15, hay ? T.sub : rd::hex(0x8C1D12), rd::Left, 210);
}

// ── Escribir: la ventana de siempre con una línea ──
bool teclado(const std::string& titulo, const std::string& guia, const std::string& antes, std::string& sale, int mas) {
    if (const char* k = getenv("GONDOG_KBD")) { sale = k; return true; }
    std::string s = antes, comp;
    SDL_StartTextInput();
    bool ok = false, fin = false;
    while (!fin) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { app::quit(); fin = true; }
            else if (e.type == SDL_TEXTINPUT) { if (s.size() + strlen(e.text.text) <= (size_t)mas) s += e.text.text; comp.clear(); }
            else if (e.type == SDL_TEXTEDITING) comp = e.edit.text;
            else if (e.type == SDL_KEYDOWN) {
                const auto k = e.key.keysym.sym;
                if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { ok = fin = true; }
                else if (k == SDLK_ESCAPE) fin = true;
                else if (k == SDLK_BACKSPACE && !s.empty()) { while (s.size() > 1 && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back(); s.pop_back(); }
                else if (k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) { if (char* c = SDL_GetClipboardText()) { std::string q = c; q.resize(std::min(q.size(), (size_t)mas - std::min((size_t)mas, s.size()))); for (auto& h : q) if ((unsigned char)h < 32) h = ' '; s += q; SDL_free(c); } }
            }
        }
        rd::begin_frame();
        rd::rect(0, 0, plat::W, plat::H, 0, rd::hex(0x2C1D11));
        rd::image(ui::asset("madera.jpg"), 0, 0, plat::W, plat::H, 0);
        const float w = 760, h = 250, x = (plat::W - w) / 2, y = (plat::H - h) / 2;
        ui::panel(x, y, w, h, 28, 1, true);
        rd::text(titulo, plat::W / 2.0f, y + 32, 26, T.text, rd::Center, w - 60, true);
        rd::rect(x + 36, y + 92, w - 72, 56, 14, T.field);
        std::string v = s + comp;
        while (rd::text_w(v, 20) > w - 120) { do v.erase(0, 1); while (!v.empty() && ((unsigned char)v[0] & 0xC0) == 0x80); } // se ve el final
        const float f = rd::text(v.empty() ? guia : v, x + 56, y + 108, 20, v.empty() ? T.sub : T.text);
        if (SDL_GetTicks() / 500 % 2) rd::rect(x + 58 + (v.empty() ? 0 : f), y + 106, 2, 28, 0, T.text);
        rd::text(tr_ui("Enter para guardar · Esc para cancelar", "Enter to save · Esc to cancel"), plat::W / 2.0f, y + 184, 18, T.sub, rd::Center);
        rd::end_frame();
    }
    SDL_StopTextInput();
    if (ok) sale = s;
    return ok;
}

// ── Archivos de la PC ──
namespace {
struct Hay { std::string p; uint64_t size; };
void recorre(const std::string& d, std::vector<Hay>& v, int hondo = 0) {
    DIR* q = hondo > 12 ? nullptr : opendir(d.c_str());
    if (!q) return;
    while (dirent* e = readdir(q)) {
        if (e->d_name[0] == '.' || v.size() > 200000) continue;
        const std::string p = d + "/" + e->d_name;
        struct stat s;
        if (stat(p.c_str(), &s)) continue;
        if (S_ISDIR(s.st_mode)) recorre(p, v, hondo + 1);
        else v.push_back({p, (uint64_t)s.st_size});
    }
    closedir(q);
}
std::string abajo(std::string s) { for (auto& c : s) c = tolower((unsigned char)c); return s; }
int parecido(const std::string& a, const std::string& b) { // cuántas carpetas del final son iguales
    int n = 0;
    size_t i = a.size(), j = b.size();
    for (;;) {
        const size_t x = i ? a.rfind('/', i - 1) : std::string::npos, y = j ? b.rfind('/', j - 1) : std::string::npos;
        const size_t ax = x == std::string::npos ? 0 : x + 1, by = y == std::string::npos ? 0 : y + 1;
        if (a.compare(ax, i - ax, b, by, j - by)) return n;
        n++;
        if (x == std::string::npos || y == std::string::npos) return n;
        i = x; j = y;
    }
}
bool copia(const std::string& a, const std::string& z, const std::atomic<bool>& para, const std::function<void(uint64_t)>& va) {
    const int i = open(a.c_str(), O_RDONLY | O_BINARY | O_CLOEXEC), o = i < 0 ? -1 : open(z.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_BINARY | O_CLOEXEC, 0644);
    bool ok = o >= 0;
    uint64_t n = 0;
#ifdef __linux__
    while (ok && !para) { // en btrfs o xfs no gasta espacio de más
        const ssize_t k = copy_file_range(i, nullptr, o, nullptr, 64u << 20, 0);
        if (k < 0) { ok = false; break; }
        if (!k) break;
        va(n += k);
    }
    if (!ok && !n && o >= 0) ok = true;
    if (ok && n) { struct stat s; if (!fstat(i, &s) && n == (uint64_t)s.st_size) { close(i); return !close(o) && !para; } }
#endif
    std::vector<char> b(4u << 20);
    while (ok && !para) {
        const long long k = read(i, b.data(), b.size());
        if (k < 0) ok = false;
        if (k <= 0) break;
        ok = write(o, b.data(), k) == k;
        va(n += k);
    }
    if (i >= 0) close(i);
    if (o >= 0) ok = !close(o) && ok;
    return ok && !para;
}
} // namespace

std::string mete_juego(const std::string& juego, const std::string& dir, const std::atomic<bool>& para) {
    std::vector<Hay> v;
    app::set_busy_msg(tr_ui("Buscando los archivos…", "Looking for the files…"));
    recorre(dir, v);
    std::vector<std::pair<files::Piece, const Hay*>> q;
    std::string malo;
    uint64_t total = 0;
    for (auto& p : files::check(juego)) {
        if (p.state == files::Ok) continue;
        const std::string n = abajo(p.name());
        const bool parte = n.size() == 1;
        const Hay* m = nullptr;
        int mp = 0;
        for (auto& h : v) {
            if (abajo(h.p.substr(h.p.rfind('/') + 1)) != n) continue;
            if (parte) { const std::string d = h.p.substr(0, h.p.rfind('/')); if (abajo(d.substr(d.rfind('/') + 1)).find("romfs") == std::string::npos) continue; }
            const int s = parecido("/" + p.path, h.p) + (h.size ? 1 : 0);
            if (s <= mp) continue;
            uint8_t b[256] = {0};
            FILE* f = fopen(h.p.c_str(), "rb");
            const size_t k = f ? fread(b, 1, sizeof(b), f) : 0;
            if (f) fclose(f);
            const std::string no = files::refuse(p.path, b, k);
            if (!no.empty()) { malo = no; continue; }
            m = &h; mp = s;
        }
        if (m) { q.push_back({p, m}); total += m->size; }
    }
    if (q.empty()) return malo.empty() ? tr_ui("En esa carpeta no están los archivos que faltan.", "The missing files are not in that folder.") : malo;
    const std::string casa = files::home(juego) + "/";
    uint64_t van = 0;
    for (auto& [p, h] : q) {
        const std::string z = casa + p.path, t = z + ".parte";
        core::make_dirs(z.substr(0, z.rfind('/')));
        const std::string n = p.name();
        if (!copia(h->p, t, para, [&](uint64_t k) { app::set_busy_msg(tr_ui("Copiando ", "Copying ") + n + "… " + std::to_string((van + k) * 100 / std::max<uint64_t>(1, total)) + " %"); })) {
            unlink(t.c_str());
            return para ? "" : tr_ui("No se pudo copiar ", "Could not copy ") + n + tr_ui(". Revisa el espacio libre.", ". Check the free space.");
        }
        van += h->size;
        unlink(z.c_str());
        if (rename(t.c_str(), z.c_str())) return tr_ui("No se pudo copiar ", "Could not copy ") + n + ".";
    }
    return "";
}

std::string junta_arboles(const std::string& dir, std::string& zip) {
    std::vector<Hay> v;
    recorre(dir, v);
    std::vector<const Hay*> q;
    for (size_t i = 0; i < mods::kTreesCount; i++)
        for (auto& h : v) if (h.size == mods::kTrees[i].size && h.p.substr(h.p.rfind('/') + 1) == mods::kTrees[i].file) { q.push_back(&h); break; }
    if (q.size() != mods::kTreesCount) return q.empty() ? tr_ui("Ahí no están los árboles: elige la carpeta romfs de tu copia, la de antes de prepararla.", "The trees are not there: choose the romfs folder from your copy, before you prepared it.") : tr_ui("Faltan archivos o no son los originales: elige la carpeta romfs de tu copia, la de antes de prepararla.", "Some files are missing or are not the originals: choose the romfs folder from your copy, before you prepared it.");
    core::make_dirs("switch/gondog/recibido");
    zip = "switch/gondog/recibido/arboles.zip";
    archive* a = archive_write_new();
    archive_write_set_format_zip(a);
    archive_write_zip_set_compression_store(a);
    bool ok = archive_write_open_filename(a, zip.c_str()) == ARCHIVE_OK;
    for (auto* h : q) {
        core::Bytes b;
        ok = ok && core::read_file(h->p, b) && b.size() == h->size;
        if (!ok) break;
        archive_entry* e = archive_entry_new();
        archive_entry_set_pathname(e, ("romfs/Model/" + h->p.substr(h->p.rfind('/') + 1)).c_str());
        archive_entry_set_size(e, b.size());
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0644);
        ok = archive_write_header(a, e) == ARCHIVE_OK && archive_write_data(a, b.data(), b.size()) == (la_ssize_t)b.size();
        archive_entry_free(e);
    }
    ok = archive_write_close(a) == ARCHIVE_OK && ok;
    archive_write_free(a);
    return ok ? "" : tr_ui("No se pudieron leer los árboles.", "Could not read the trees.");
}

// Por niveles y con tope: unos segundos como mucho. Dentro de un romfs no se entra, tiene 186 mil archivos.
std::string busca_arboles(const std::atomic<bool>& para) {
#ifdef _WIN32
    const char* h = getenv("USERPROFILE");
#else
    const char* h = getenv("HOME");
#endif
    std::deque<std::pair<std::string, int>> q;
    if (h) for (const char* s : {"/Downloads", "/Descargas", "/Desktop", "/Escritorio", "/Documents", "/Documentos", ""}) q.push_back({std::string(h) + s, 0});
    const auto fin = std::chrono::steady_clock::now() + std::chrono::seconds(12);
    std::set<std::string> ya;
    while (!q.empty() && !para && std::chrono::steady_clock::now() < fin) {
        auto [d, hondo] = q.front();
        q.pop_front();
        struct stat s;
        if (!ya.insert(d).second) continue;
        if (!stat((d + "/Model").c_str(), &s)) {
            size_t n = 0;
            for (size_t i = 0; i < mods::kTreesCount; i++) n += !stat((d + "/Model/" + mods::kTrees[i].file).c_str(), &s) && (uint64_t)s.st_size == mods::kTrees[i].size;
            if (n == mods::kTreesCount) return d;
            if (n || !stat((d + "/Tex").c_str(), &s)) continue;
        }
        DIR* o = hondo > 7 ? nullptr : opendir(d.c_str());
        if (!o) continue;
        int van = 0;
        while (dirent* e = readdir(o)) {
            if (e->d_name[0] == '.' || ++van > 4000) continue;
#ifdef _DIRENT_HAVE_D_TYPE
            if (e->d_type != DT_DIR) continue;
#else
            if (stat((d + "/" + e->d_name).c_str(), &s) || !S_ISDIR(s.st_mode)) continue;
#endif
            q.push_back({d + "/" + e->d_name, hondo + 1});
        }
        closedir(o);
    }
    return "";
}

bool misma_imagen(const std::string& juego, const std::string& dir, std::string& partes, std::string& err) {
    auto i = diet::open_image(juego);
    struct stat s;
    for (const char* x : {"", "/romfs.o2n-image", "/romfs", "/updates/131072/romfs.o2n-image"}) if (!stat((dir + x + "/0").c_str(), &s)) { partes = dir + x; break; }
    auto o = partes.empty() ? nullptr : diet::open_parts(partes);
    if (!o) { err = tr_ui("Elige la carpeta donde están los archivos 0, 1, 2, 3 y 4 originales.", "Choose the folder with the original files 0, 1, 2, 3 and 4."); return false; }
    if (!i || i->parts != o->parts) { err = tr_ui("Esos archivos no son los de tu juego: pesan distinto.", "Those files are not your game’s: their sizes are different."); return false; }
    return true;
}
} // namespace gdpc

// ── Conectar ──
namespace {
struct Conecta : Screen {
    std::thread th;
    std::atomic<bool> fin{false}, pausa{false};
    std::mutex mu;
    std::unique_ptr<remoto::Consola> esta;
    std::vector<std::string> sd;
    int sel = 0;
    bool listo = false;
    float desde = app::time();
    ui::Focus foco;
    Conecta() {
        th = std::thread([this] {
            for (int i = 0; !fin; i++) {
                if (!pausa && i % 15 == 0) {
                    std::unique_ptr<remoto::Consola> c;
                    if (const char* e = getenv("GONDOG_SWITCH")) { const char* v = getenv("GONDOG_MBS"); c = remoto::en_carpeta(e, v ? atof(v) : 0); if (!c->viva()) c.reset(); }
                    else if (!getenv("GONDOG_TARJETA")) c = remoto::busca();
                    auto t = gdpc::tarjetas();
                    std::lock_guard<std::mutex> l(mu);
                    sd = t;
                    if (c && !pausa) esta = std::move(c);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        });
    }
    ~Conecta() override { fin = true; if (th.joinable()) th.join(); }
    void entra() {
        listo = true;
        pausa = true;
        app::push(make_home_screen());
    }
    void tarjeta(const std::string& d) {
        std::string e;
        if (d.empty()) return;
        if (d == "?") { app::dialog(tr_ui("Arrástrala aquí", "Drag it here"), tr_ui("No encontré con qué abrir carpetas. Arrastra la tarjeta a esta ventana.", "No file picker was found. Drag the card onto this window.")); return; }
        if (cable::usa_tarjeta(d, e)) entra();
        else app::dialog(tr_ui("No se pudo", "Something went wrong"), e);
    }
    int n() { std::lock_guard<std::mutex> l(mu); return std::min<int>(sd.size(), 2) + 1; }
    static constexpr float X1 = 40, W1 = 660, X2 = 720, W2 = 520, Y = 150, Z = 660;
    static float by(int i, int n) { return Z - 30 - 56 - (n - 1 - i) * 68.f; }
    void pulsa(int i) {
        std::string d;
        { std::lock_guard<std::mutex> l(mu); if (i < (int)std::min<size_t>(sd.size(), 2)) d = sd[i]; }
        tarjeta(d.empty() ? gdpc::elige_carpeta(tr_ui("Elige la tarjeta SD de tu Switch", "Choose your Switch’s SD card")) : d);
    }
    void update(const Input& in) override {
        if (listo) return;
        if (in.down & (B_PLUS | B_B)) { app::quit(); return; }
        if (const char* e = getenv("GONDOG_TARJETA")) { tarjeta(e); return; }
        std::string p;
        if (gdpc::soltado(p)) { tarjeta(p); return; }
        {
            std::unique_lock<std::mutex> l(mu);
            if (esta) {
                auto c = std::make_shared<std::unique_ptr<remoto::Consola>>(std::move(esta));
                l.unlock();
                pausa = true;
                auto err = std::make_shared<std::string>();
                auto ok = std::make_shared<bool>(false);
                app::run_busy(tr_ui("Switch encontrada. Leyendo…", "Switch found. Reading…"), [=](const std::atomic<bool>& s) { *ok = cable::abre(std::move(*c), [](const std::string& m) { app::set_busy_msg(m); }, s, *err); }, [=, this] {
                    if (*ok) { entra(); return; }
                    app::dialog(tr_ui("No se pudo leer la Switch", "Could not read your Switch"), *err, {tr_ui("Otra vez", "Try again")}, [this](int) { pausa = false; });
                });
                return;
            }
        }
        const int k = n();
        sel = std::clamp(sel + (in.rep & B_DOWN ? 1 : 0) - (in.rep & B_UP ? 1 : 0), 0, k - 1);
        if (in.down & B_A) pulsa(sel);
        if (in.tap) for (int i = 0; i < k; i++) if (ui::hit(in, X2 + 30, by(i, k), W2 - 60, 56)) { sel = i; pulsa(i); return; }
        if ((in.down & B_X) || (in.tap && ui::hit(in, X2 + W2 - 220, 66, 220, 44))) {
            gd_mode = gd_en ? GD_SPANISH : GD_ENGLISH;
            gd_en = gd_mode == GD_ENGLISH;
            const std::string q = gd_en ? "en" : "es";
            core::write_file(gdpc::casa() + "/language.txt", core::Bytes(q.begin(), q.end()));
        }
    }
    void draw(float) override {
        rd::text("GonDog", X1 + 4, 40, 44, ui::kGold, rd::Left, 0, true);
        rd::text(tr_ui("Prepara Zelda en tu Switch desde la PC: lo más lento se hace aquí.", "Set up Zelda on your Switch from your computer: the slow part is done here."), X1 + 5, 98, 20, ui::kLight);
        rd::rect(X2 + W2 - 220, 66, 220, 44, 16, rd::hex(0xF3E2BB, 0.14f));
        rd::text(gd_en ? "X   English" : "X   Español", X2 + W2 - 110, 75, 19, ui::kLight, rd::Center, 0, true);
        ui::panel(X1, Y, W1, Z - Y, 24);
        ui::panel(X2, Y, W2, Z - Y, 24);
        float y = Y + 34;
        rd::text(tr_ui("Con el cable", "With the cable"), X1 + 36, y, 30, T.text, rd::Left, 0, true);
        y += 66;
        int k = 0;
        auto paso = [&](const std::string& s) {
            rd::circle(X1 + 53, y + 15, 17, T.accent);
            rd::text(std::to_string(++k), X1 + 53, y + 3, 18, T.on_accent, rd::Center, 0, true);
            y += std::max(34.f, rd::text_wrap(s, X1 + 88, y + 2, 21, T.text, W1 - 130, 29)) + 24;
        };
        paso(tr_ui("Conecta la Switch a esta PC con un cable USB que pase datos.", "Connect your Switch to this computer with a USB data cable."));
        paso(tr_ui("En la Switch, cierra Zelda y abre DBI, pero no con el icono de Zelda.", "On your Switch, close Zelda and open DBI, but not from Zelda’s icon."));
        paso(tr_ui("Elige «Run MTP responder» y déjalo abierto hasta terminar.", "Choose “Run MTP responder” and leave it open until you finish."));
        if (app::time() - desde > 20) {
#ifdef _WIN32
            const char* nota = tr_ui("¿No aparece? Prueba otro cable o puerto, y cierra otros programas que usen la Switch. Si no, usa la tarjeta SD.", "Can’t find it? Try another cable or port, and close other programs that use the Switch. Otherwise, use the SD card.");
#else
            const char* nota = tr_ui("¿No aparece? Prueba otro cable o puerto. Si tu sistema no abre celulares por cable, instala gvfs-mtp (gvfs-backends en Debian y Ubuntu), o usa la tarjeta SD.", "Can’t find it? Try another cable or port. If your system can’t open phones over USB, install gvfs-mtp (gvfs-backends on Debian and Ubuntu), or use the SD card.");
#endif
            rd::text_wrap(nota, X1 + 34, Z - 176, 18, T.sub, W1 - 68, 26);
        }
        ui::spinner(X1 + 56, Z - 58, 14, T.accent);
        rd::text(tr_ui("Buscando la Switch… entra sola al encontrarla.", "Looking for your Switch… it continues by itself."), X1 + 88, Z - 71, 20, T.sub, rd::Left, W1 - 120);
        y = Y + 34;
        rd::text(tr_ui("Con la tarjeta SD", "With the SD card"), X2 + 32, y, 30, T.text, rd::Left, 0, true);
        y += 62;
        rd::text_wrap(tr_ui("Apaga la Switch, saca la tarjeta y ponla en esta PC. Es lo más rápido.", "Turn off your Switch, take out the card and put it in this computer. This is the fastest way."), X2 + 32, y, 20, T.sub, W2 - 64, 28);
        std::vector<std::string> v;
        { std::lock_guard<std::mutex> l(mu); v.assign(sd.begin(), sd.begin() + std::min<size_t>(sd.size(), 2)); }
        const int c = v.size() + 1;
        for (int i = 0; i < c; i++) ui::button(X2 + 30, by(i, c), W2 - 60, 56, i < c - 1 ? tr_ui("Usar ", "Use ") + v[i].substr(v[i].size() > 1 ? v[i].rfind('/', v[i].size() - 2) + 1 : 0) : tr_ui("Elegir la tarjeta", "Choose the card"), i < c - 1 ? UG_CARD : UG_FOLDER, i < c - 1 || c == 1);
        sel = std::clamp(sel, 0, c - 1);
        foco.to(X2 + 30, by(sel, c), W2 - 60, 56, 28, 1 / 60.f);
        foco.draw();
    }
    Hints hints() override { return {}; }
};
} // namespace
Screen* make_connect_screen() { return new Conecta; }

// En la PC no hace falta la página de la red: los archivos se eligen o se arrastran.
#include "lan.hpp"
namespace lan {
std::shared_ptr<Source> open(const std::string&, const std::atomic<bool>&, std::string&, std::string&) { return nullptr; }
std::shared_ptr<Mail> mail(Kind, std::string&, std::string&) { return nullptr; }
std::shared_ptr<Inbox> receive(const std::string&, std::string&, std::string&) { return nullptr; }
} // namespace lan
