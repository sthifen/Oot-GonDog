#include "language.hpp"
// GonDog: barra lateral a la izquierda y, a la derecha, la sección elegida.
#include <algorithm>
#include <mutex>
#include <thread>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"

#include "app.hpp"
#include "core.hpp"
#include "cover.hpp"
#include "icons.hpp"
#include "lan.hpp"
#include "logo.inc"
#include "net.hpp"
#include "rapidos.hpp"
#include "report.hpp"
#include "qrcodegen.h"

using ui::T;

namespace {
constexpr float DT = 1 / 60.f;
constexpr float CX = 328, CW = 920, TOP = 116, BOT = 628; // área de la derecha
enum Section { Versions, Character, Cover, Mods, Reports, Github, UpdateApp };

// Una fila de Versiones: un release, o una versión sin publicar que está instalada o guardada.
struct Version {
    core::Release rel; // vacío si no está publicada
    std::string name, sub, backup;
    std::vector<core::Note> notes;
    bool published = false, installed = false, best = false;
};
struct Model {
    core::Status st;
    std::vector<core::Release> rel;
    std::vector<Version> ver;
    diet::State diet = diet::Unknown;
    mods::Info mods;
    rapidos::Info fast;
    std::vector<files::Piece> files;
    std::string net_err, self_sha;
} g;

rd::Color warn() { return rd::hex(0x8C1D12); }

rd::Tex decode(const uint8_t* p, size_t n) {
    int w, h, c;
    rd::Tex t;
    if (stbi_uc* px = stbi_load_from_memory(p, (int)n, &w, &h, &c, 4)) {
        t = rd::upload_rgba(w, h, px);
        stbi_image_free(px);
    }
    return t;
}
rd::Tex make_qr(const char* url) {
    uint8_t q[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    if (!qrcodegen_encodeText(url, tmp, q, qrcodegen_Ecc_MEDIUM, 1, 10, qrcodegen_Mask_AUTO, true)) return {};
    int n = qrcodegen_getSize(q), k = 8, s = (n + 4) * k;
    std::vector<uint8_t> px((size_t)s * s * 4, 255);
    for (int y = 0; y < s; y++)
        for (int x = 0; x < s; x++) {
            int mx = x / k - 2, my = y / k - 2;
            if (mx >= 0 && my >= 0 && mx < n && my < n && qrcodegen_getModule(q, mx, my)) memset(&px[((size_t)y * s + x) * 4], 17, 3);
        }
    return rd::upload_rgba(s, s, px.data());
}

#include "notes.inc"

void list_versions(Model& m) {
    m.ver.clear();
    const core::Release* top = core::newest(m.rel);
    for (auto& r : m.rel) {
        Version v;
        v.rel = r;
        v.name = gd_label(r.name);
        v.notes = english_notes(r.tag, r.notes);
        v.published = true;
        v.best = &r == top;
        v.installed = m.st.installed && r.tag == m.st.tag;
        v.sub = v.best ? tr_ui("Recomendada", "Recommended") : r.old ? tr_ui("Vieja", "Older build") : r.date;
        m.ver.push_back(v);
    }
    // Lo que no está publicado también se puede elegir: queda guardado al cambiar de versión.
    size_t at = 0;
    std::vector<std::string> seen;
    auto add = [&](const std::string& name, const std::string& backup, bool inst) {
        Version v;
        v.name = gd_label(name);
        v.backup = backup;
        v.installed = inst;
        v.sub = inst ? tr_ui("Sin publicar", "Unpublished") : tr_ui("Guardada aquí", "Saved locally");
        v.notes = {{'p', inst ? tr_ui("Es la que tienes. No está publicada en GitHub: al cambiar de versión se guarda aquí.", "This build isn’t on GitHub. GonDog will save a local copy before switching versions.")
                              : tr_ui("No está publicada en GitHub. Se guardó en tu consola, con sus ajustes, al cambiar de versión.", "GonDog saved this build and its settings when you switched versions. It isn’t on GitHub.")}};
        m.ver.insert(m.ver.begin() + at++, v);
    };
    if (m.st.installed && m.st.tag.empty()) {
        add(m.st.label, "", true);
        seen.push_back(title::installed_cnmt());
    }
    for (auto& b : core::backups()) {
        if (!b.tag.empty() || b.cnmt.empty() || std::find(seen.begin(), seen.end(), b.cnmt) != seen.end()) continue;
        seen.push_back(b.cnmt);
        add(b.label, b.id, false);
    }
}
// Lo que hay que saber del juego para la sección Adicionales. Lee la SD: nunca en el hilo de la pantalla.
void look(Model& m) {
    core::trace("revisar texturas");
    m.files.clear();
    if (!m.st.title_data) m.files = files::check(m.st.folder);
    m.diet = m.st.title_data ? diet::InTitle : diet::check(m.st.folder);
    core::trace("revisar personaje");
    m.mods = {};
    if (m.st.title_data) m.mods.have = title::has_data(2) ? 7 : 0;
    else m.mods = mods::check(m.st.folder, m.diet);
    core::trace("revisar shaders");
    if (m.st.title_data) m.fast.state = rapidos::Done;
    else {
        if (m.st.installed) rapidos::fit(m.st.folder, m.mods.version);
        m.fast = rapidos::check(m.st.folder);
    }
}
void load_local(Model& m) {
    core::trace("leer version instalada");
    m.st = core::status();
    look(m);
    core::trace("armar lista");
    list_versions(m);
    core::trace("lista completa");
}

// ───────── Personas (se cargan aparte, al entrar) ─────────
struct People {
    struct P { core::Person who; core::Bytes img; rd::Tex tex; bool ready = false; };
    std::vector<P> list;
    std::string err;
    std::mutex mu;
    std::thread th;
    std::atomic<bool> stop{false}, busy{false};
    void load() {
        if (busy || !list.empty()) return;
        if (th.joinable()) th.join();
        busy = true;
        err.clear();
        th = std::thread([this] {
            HttpResult r = http_get(core::kPeople, &stop, 30);
            std::vector<core::Person> v;
            bool ok = r.ok && core::parse_people(r.body, v);
            {
                std::lock_guard<std::mutex> lk(mu);
                if (!ok) err = r.ok ? tr_ui("GitHub respondió algo inesperado.", "GitHub returned an unexpected response.") : r.error;
                for (auto& p : v) list.push_back({p, {}, {}, false});
            }
            for (size_t i = 0; i < v.size() && !stop; i++) {
                HttpResult a = http_get(v[i].avatar, &stop, 20);
                std::lock_guard<std::mutex> lk(mu);
                if (a.ok) list[i].img = std::move(a.body);
                list[i].ready = a.ok;
            }
            busy = false;
        });
    }
    ~People() {
        stop = true;
        if (th.joinable()) th.join();
        for (auto& p : list) rd::destroy(p.tex);
    }
};

// ───────── Trabajo en marcha: todo lo que falte, en orden ─────────
struct Work {
    enum Step { Fix, Make, Squeeze, Shade }; // comprimir borra las texturas de las que salen los adicionales: va después
    std::atomic<uint64_t> done{0}, total{0};
    std::atomic<bool> stop{false}, end{false};
    const std::vector<Step> steps;
    std::atomic<size_t> at{0};
    bool fixed = false; // las partes estaban revueltas y ya no: falta comprimir antes de jugar
    bool began = false; // alcanzó a mirar cómo quedó
    std::string err;    // "" si todo salió bien
    unsigned skipped = 0;
    Model after;        // cómo quedó
    std::thread th;
    float bar = 0, from_t = 0;
    uint64_t from = 0;
    size_t shown = 0;
    std::shared_ptr<lan::Source> pc; // las texturas enteras, desde el navegador de una PC
    std::string url;
    Work(std::vector<Step> s, bool from_pc = false) : steps(std::move(s)) {
        if (from_pc && !(pc = lan::open(g.st.folder, stop, url, err))) { end = true; return; }
        std::string f = g.st.folder;
        diet::State d = g.diet;
        th = std::thread([this, f, d]() mutable {
            if (pc) {
                title::begin_work();
                while (!stop && !pc->ready()) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                title::end_work();
            }
            for (size_t i = 0; i < steps.size() && err.empty() && !stop; i++) {
                done = total = 0;
                at = i;
                core::trace(steps[i] == Fix ? "paso: reparar" : steps[i] == Make ? "paso: adicionales" : steps[i] == Squeeze ? "paso: aligerar" : "paso: shaders");
                if (steps[i] == Fix) {
                    diet::Result r = diet::repair(f, done, total, stop);
                    core::trace(("reparar: " + std::to_string(r.rc) + ", " + std::to_string(r.cut) + " " + r.err).c_str());
                    if (r.rc < 0) err = r.err;
                    fixed = r.rc == 0;
                    d = diet::check(f);
                } else if (steps[i] == Make) {
                    mods::Result r = mods::run(f, d, done, total, stop, pc);
                    err = r.err;
                    if (pc) pc->finish(r.rc == 0 && err.empty() ? tr_ui("Listo. Ya puedes cerrar esta página.", "Done. You can close this page.") : r.rc == 1 ? tr_ui("Se detuvo en la Switch.", "Stopped on the Switch.") : err);
                } else if (steps[i] == Squeeze) {
                    diet::Result r = diet::run(f, done, total, stop);
                    if (r.rc < 0) err = r.err;
                    // La compresión cambia la tabla de tamaños: los adicionales se ajustan a la nueva.
                    if (r.rc == 0) {
                        core::trace("ajustar adicionales");
                        std::string e = mods::reseal(f);
                        if (!e.empty()) core::trace(("ajustar adicionales: " + e).c_str());
                    }
                } else {
                    rapidos::Result r = rapidos::run(f, done, total, stop);
                    if (r.rc < 0) err = r.err;
                    skipped = r.rc == 0 ? r.skipped : 0;
                }
            }
            after.st = core::status();
            look(after);
            began = true;
            core::trace("trabajo terminado");
            end = true;
        });
    }
    ~Work() {
        stop = true;
        if (th.joinable()) th.join();
    }
};

struct Home : Screen {
    int sec = Versions, ver = 0;
    bool in_content = false, started = false;
    float scroll = 0, max_scroll = 0, drag0 = 0, list_scroll = 0;
    ui::Focus focus;
    ui::Spring pill;
    rd::Tex logo, qr;
    People people;
    std::unique_ptr<Work> job;
    std::shared_ptr<lan::Inbox> box; // recibiendo los archivos del juego
    std::string box_url;
    std::vector<files::Piece> box_has;
    float box_t = 0;
    // Reportar
    report::Answers ans;
    std::unique_ptr<report::Report> rep;
    std::string rep_url, rep_err;
    rd::Tex rep_qr;
    int rep_at = 0;
    // Portada
    struct Art { std::string id, name; core::Bytes img; rd::Tex tex; };
    std::vector<Art> arts;
    std::string art_now;
    int art = 0;
    float art_scroll = 0;
    bool arts_ready = false;

    ~Home() override {
        for (auto& a : arts) rd::destroy(a.tex);
        close_box();
        report::stop();
        rd::destroy(rep_qr);
        rd::destroy(logo);
        rd::destroy(qr);
    }

    // ── Acciones ──
    void refresh() {
        auto m = std::make_shared<Model>();
        app::run_busy(tr_ui("Buscando versiones…", "Checking for updates…"),
            [=](const std::atomic<bool>& cancel) {
                app::set_cancelable(true);
                core::trace("leer esta app");
                core::Bytes b;
                if (!app::self_path().empty() && core::read_file(app::self_path(), b)) m->self_sha = core::sha_hex(b.data(), b.size());
                const char* url = core::kReleases;
#ifndef __SWITCH__
                if (const char* e = getenv("GONDOG_RELEASES")) url = e;
#endif
                core::trace("preguntar a GitHub");
                HttpResult r = http_get(url, &cancel, 30);
                core::trace(r.ok ? "GitHub respondio" : ("GitHub fallo: " + r.error).c_str());
                if (!r.ok && r.status >= 400 && !cancel) {
                    const char* copy = core::kReleasesCopy;
#ifndef __SWITCH__
                    if (const char* e = getenv("GONDOG_COPY")) copy = e;
#endif
                    HttpResult c = http_get(copy, &cancel, 30);
                    core::trace(c.ok ? "la copia respondio" : ("la copia fallo: " + c.error).c_str());
                    if (c.ok) r = std::move(c);
                    else if (r.status == 403 || r.status == 429) r.error = tr_ui("GitHub limitó las consultas de tu red. Prueba en una hora o con otra red.", "GitHub has temporarily limited requests from this network. Try again in an hour or switch networks.");
                }
                app::set_cancelable(false);
                if (!r.ok) m->net_err = r.error;
                else if (core::parse_releases(r.body, m->rel, m->net_err)) core::recognize(m->rel, cancel);
                load_local(*m);
            },
            [=, this] {
                core::trace("mostrar");
                g = *m;
                select_best();
                if (!g.st.pending.empty())
                    app::dialog(tr_ui("Un cambio quedó a medias", "Version change interrupted"), tr_ui("Puedo dejar el juego como estaba antes.", "Restore the previous version of Zelda?"), {tr_ui("Luego", "Later"), tr_ui("Restaurar", "Restore")},
                                [this](int b) { if (b == 1) restore(g.st.pending, tr_ui("Todo quedó como antes", "Previous version restored")); });
                else if (g.diet == diet::Halfway)
                    app::dialog(tr_ui("Se cortó a la mitad", "Setup interrupted"), tr_ui("No abras el juego todavía: hay que terminarla.", "Finish preparing Zelda before you start the game."), {tr_ui("Luego", "Later"), tr_ui("Terminar", "Finish")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (g.st.new_packs) warn_packs(nullptr);
                else if (new_app())
                    app::dialog(tr_ui("Hay una versión nueva de GonDog", "A new version of GonDog is available"), tr_ui("Se descarga, se cierra y se vuelve a abrir sola.", "It downloads, closes and opens again by itself."),
                                {tr_ui("Luego", "Later"), tr_ui("Actualizar", "Update")}, [this](int b) { if (b == 1) update_app(); });
                // Sin red o con una app vieja no se puede saber si es otra: no se dice nada.
                else if (!g.st.was.empty() && (g.st.label != core::kUnknown || g.net_err.empty())) changed_outside();
                else if (g.diet == diet::Mixed && g.mods.version)
                    app::dialog(tr_ui("El juego no va a abrir así", "Zelda won’t start"), tr_ui("Hay archivos de antes y de después de comprimir revueltos, y así el juego no abre. Se arregla aquí, sin PC.", "Files from before and after compression are mixed, so the game won’t start. GonDog can fix it here, without a computer."), {tr_ui("Luego", "Later"), tr_ui("Reparar", "Repair")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (missing()) { sec = Character; in_content = true; } // el dibujo dice cuáles y dónde
                else if (todo())
                    app::dialog(tr_ui("Falta preparar el juego", "The game isn’t ready yet"), tr_ui("Un botón hace todo lo que falta. Tus partidas no se tocan.", "One button does everything that’s left. Your saves stay untouched."),
                                {tr_ui("Luego", "Later"), tr_ui("Preparar todo", "Set up everything")}, [this](int b) { if (b == 1) prepare(); });
                else announce();
            });
    }
    // Las versiones de prueba de Ounce2NX usan el mismo título y la misma carpeta: una reemplaza a la otra.
    void changed_outside() {
        const core::Release* old = nullptr;
        for (auto& r : g.rel)
            if (!g.st.was_tag.empty() && r.tag == g.st.was_tag) old = &r;
        const bool unknown = g.st.label == core::kUnknown;
        app::dialog(unknown ? tr_ui("No reconozco esta versión", "Unrecognized version") : tr_ui("Cambió la versión de Zelda", "Your Zelda version changed"),
                    tr_ui("Tenías ", "You had ") + gd_label(g.st.was) + (unknown ? tr_ui(" y la de ahora no está entre las publicadas. Si el juego abre bien, déjala.", ", and the current one isn’t a published version. If the game starts fine, keep it.") : tr_ui(" y ahora hay ", " and now you have ") + g.st.label + ".") +
                        (old ? tr_ui(" ¿La pongo otra vez? La actual se guarda.", " Put it back? The current one will be backed up.") : ""),
                    {tr_ui("Dejar la actual", "Keep current"), old ? tr_ui("Volver a ", "Go back to ") + gd_label(old->name) : tr_ui("Ver versiones", "See versions")}, [this, r = old ? *old : core::Release{}](int b) {
                        if (b == 0) { core::accept_change(); g.st.was.clear(); }
                        else if (r.tag.empty()) { sec = Versions; in_content = true; }
                        else change(gd_label(r.name) + tr_ui(" instalada", " installed"), [r](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    void warn_packs(std::function<void()> go) {
        app::dialog(tr_ui("Este archivo de shaders no sirve", "This shader file won’t work"),
                    tr_ui("Tu ", "Your ") + g.st.new_pack + tr_ui(" se hizo con el Ounce2NX normal y Zelda no lo puede leer. Hazlo con la versión para Zelda (arthur-moebios). Tu NSP está bien.", " was made with the regular Ounce2NX and Zelda can’t read it. Make it with the Zelda version (arthur-moebios). Your NSP is fine."),
                    go ? std::vector<std::string>{tr_ui("Cancelar", "Cancel"), tr_ui("Instalar igual", "Install anyway")} : std::vector<std::string>{tr_ui("Entendido", "OK")},
                    [go](int b) { if (go && b == 1) go(); }, 0);
    }
    // Solo si lo instalado está publicado: una versión propia puede ser más nueva que la recomendada.
    void announce() {
        const core::Release* top = core::newest(g.rel);
        if (!top || !g.st.installed || g.st.tag.empty() || g.st.tag == top->tag) return;
        app::dialog(tr_ui("Hay una versión nueva: ", "New build available — ") + gd_label(top->name), tr_ui("Mira qué trae e instálala cuando quieras.", "See what’s new before you install this build."), {tr_ui("Luego", "Later"), tr_ui("Ver", "View details")},
                    [this](int b) { if (b == 1) { sec = Versions; in_content = true; } });
    }
    void select_best() {
        ver = 0;
        for (size_t i = 0; i < g.ver.size(); i++)
            if (g.ver[i].best) ver = i;
        scroll = 0;
    }
    using Job = std::function<bool(const std::atomic<bool>&, const core::Say&, std::string&)>;
    void change(const std::string& msg, Job work, bool go_on = false) {
        auto err = std::make_shared<std::string>();
        auto ok = std::make_shared<bool>(false);
        auto m = std::make_shared<Model>(g);
        app::run_busy(tr_ui("Preparando…", "Preparing…"),
            [=](const std::atomic<bool>& cancel) {
                *ok = work(cancel, [](const std::string& s) {
                    app::set_cancelable(s.compare(0, 11, tr_ui("Descargando", "Downloading")) == 0);
                    app::set_busy_msg(s);
                }, *err);
                app::set_cancelable(false);
                cover::keep();
                load_local(*m);
            },
            [=, this] {
                g = *m;
                ver = std::clamp(ver, 0, std::max(0, (int)g.ver.size() - 1));
                for (size_t i = 0; i < g.ver.size(); i++)
                    if (*ok && g.ver[i].installed) ver = i;
                if (!*ok) {
                    if (*err == tr_ui("Cancelado.", "Canceled.")) app::toast(*err);
                    else app::dialog(tr_ui("No se pudo", "Something went wrong"), *err);
                } else if (go_on) prepare();
                else if (todo()) {
                    app::dialog(msg, tr_ui("Falta prepararlo: un botón hace todo lo que falta.", "It still needs setup: one button does everything that’s left."), {tr_ui("Ahora no", "Not now"), tr_ui("Preparar todo", "Set up everything")},
                                [this](int b) { if (b == 1) prepare(); });
                } else app::toast(msg);
            });
    }
    void restore(const std::string& id, const std::string& msg) {
        change(msg, [id](auto&, auto& say, auto& e) { return core::restore(id, say, e); });
    }
    void install(const Version& v, bool packs_ok = false) {
        if (g.st.new_packs && !packs_ok) {
            warn_packs([this, v] { install(v, true); });
            return;
        }
        if (g.st.only_title) {
            app::dialog(tr_ui("No se puede cambiar así", "Can’t switch versions"), core::needs_nsp());
            return;
        }
        if (missing()) { sec = Character; in_content = true; app::toast(tr_ui("Primero faltan archivos de tu juego", "Some of your game files are missing")); return; }
        app::dialog((v.installed ? tr_ui("Reponer ajustes de ", "Reset settings for ") : tr_ui("Instalar ", "Install ")) + v.name,
                    std::string(v.rel.old ? tr_ui("Es una versión vieja y puede fallar. ", "This is an old version and may not work well. ") : "") + tr_ui("Tus partidas no se tocan.", "Your saves stay untouched."),
                    {tr_ui("Cancelar", "Cancel"), v.installed ? tr_ui("Reponer", "Reset") : tr_ui("Instalar", "Install")}, [this, v](int b) {
                        if (b != 1) return;
                        if (!v.published) restore(v.backup, v.name + tr_ui(" instalada", " installed"));
                        else change(v.name + tr_ui(" instalada", " installed"), [r = v.rel](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    // El botón único: cada vez hace solo lo que falte, en este orden.
    void prepare() {
        sec = Character;
        in_content = true;
        if (missing()) { open_box(); return; }
        if (must_install()) {
            const core::Release* r = core::newest(g.rel);
            if (!r) { app::dialog(tr_ui("Falta instalar la versión", "The port isn’t installed yet"), tr_ui("Conecta la Switch a internet, cierra GonDog y ábrelo otra vez.", "Connect your Switch to the internet, then close GonDog and open it again.")); return; }
            app::dialog(tr_ui("Preparar el juego", "Set up the game"), tr_ui("Instala la ", "Installs ") + gd_label(r->name) + tr_ui(" y luego sigue con lo demás. Tus partidas no se tocan.", " and then does the rest. Your saves stay untouched."), {tr_ui("Ahora no", "Not now"), tr_ui("Empezar", "Start")}, [this, r = *r](int b) {
                if (b == 1) change("", [r](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); }, true);
            });
            return;
        }
        std::vector<Work::Step> v;
        const bool mixed = g.diet == diet::Mixed;
        if (mixed) v.push_back(Work::Fix);
        if (mixed || must_make()) v.push_back(Work::Make);
        if (must_squeeze()) v.push_back(Work::Squeeze);
        if (must_shade()) v.push_back(Work::Shade);
        const bool pc = v.empty() && only_pc();
        if (pc) v.push_back(Work::Make);
        if (v.empty()) return;
        auto go = [=, this] { job = std::make_unique<Work>(v, pc); };
        std::string t;
        if (must_squeeze() && g.diet == diet::Ready) t = tr_ui("Guarda antes en tu PC una copia de romfs.o2n-image: aligerar el juego no se deshace desde aquí.", "First, keep a copy of romfs.o2n-image on your computer: making the game lighter can’t be undone from here.");
        if (must_shade() && g.fast.need > 500) t += std::string(t.empty() ? "" : " ") + tr_ui("Los shaders tardan bastante. Déjala enchufada; puedes pausar y seguir otro día.", "Shaders take a long time. Keep the console plugged in; you can pause and continue another day.");
        if (t.empty()) go();
        else app::dialog(tr_ui("Preparar el juego", "Set up the game"), t, {tr_ui("Ahora no", "Not now"), tr_ui("Empezar", "Start")}, [go](int b) { if (b == 1) go(); });
    }
    void open_box() {
        std::string e;
        box_has = g.files;
        box = lan::receive(g.st.folder, box_url, e);
        if (!box) { app::dialog(tr_ui("No se pudo", "Something went wrong"), e); return; }
        title::begin_work();
    }
    void close_box() {
        if (!box) return;
        box.reset();
        title::end_work();
    }
    // Ya llegaron todos, o la persona salió: se vuelve a mirar la SD. go_on: seguir con lo que falte.
    void look_again(bool go_on) {
        auto m = std::make_shared<Model>(g);
        app::run_busy(tr_ui("Revisando el juego…", "Checking the game…"), [=](const std::atomic<bool>&) { app::set_cancelable(false); load_local(*m); },
                      [=, this] { g = *m; if (go_on) prepare(); });
    }
    void swap_shaders() {
        const bool mine = g.fast.own && g.fast.state == rapidos::Done;
        app::dialog(mine ? tr_ui("Volver a tus shaders", "Restore your shaders") : tr_ui("Cambiar tus shaders", "Replace your shaders"), mine ? tr_ui("Se quitan los de GonDog y quedan los que tenías antes.", "GonDog’s shaders are removed and your previous ones come back.") : tr_ui("Hace los de GonDog. Los tuyos se guardan y puedes volver a ellos. Tarda bastante.", "Makes GonDog’s shaders. Yours are saved and you can go back to them. This takes a long time."),
                    {tr_ui("Cancelar", "Cancel"), mine ? tr_ui("Volver", "Restore") : tr_ui("Cambiar", "Replace")}, [this, mine](int b) {
            if (b != 1) return;
            std::string e;
            if (!mine) job = std::make_unique<Work>(std::vector<Work::Step>{Work::Shade});
            else if (rapidos::undo(g.st.folder, e)) look_again(false);
            else app::dialog(tr_ui("No se pudo", "Something went wrong"), e);
        });
    }
    void update_app() {
        const core::Release* r = core::newest_app(g.rel);
        if (!r) return;
        auto nro = std::make_shared<core::Bytes>();
        auto err = std::make_shared<std::string>();
        core::Asset a = r->app;
        app::run_busy(tr_ui("Descargando la app…", "Downloading GonDog…"),
            [=](const std::atomic<bool>& c) { app::set_cancelable(true); core::download(a, *nro, c, *err); },
            [=] {
                if (err->empty() && !nro->empty()) app::replace_self(std::move(*nro));
                else app::toast(*err);
            });
    }
    static bool new_app() {
        const core::Release* r = core::newest_app(g.rel);
        // Más nueva = otro archivo, subido después de compilar este.
        return r && !g.self_sha.empty() && r->app.sha != g.self_sha && r->app.when > core::kBuilt;
    }

    // ── Botón principal de cada sección ("" = no hay) ──
    std::string version_button(bool& primary) const {
        primary = true;
        if (g.ver.empty()) return tr_ui("Buscar otra vez", "Try again");
        const Version& v = g.ver[ver];
        if (v.installed) return v.published && g.st.edited ? tr_ui("Reponer ajustes", "Reset settings") : "";
        return v.best && !g.st.tag.empty() ? tr_ui("Actualizar", "Update") : tr_ui("Instalar", "Install");
    }
    // Un solo botón para todo, y siempre en el mismo orden: comprimir borra las texturas de las que sale lo demás.
    static bool must_make() {
        const mods::Info& m = g.mods;
        return m.image && m.version && (!(m.have & mods::Malon) || (m.originals && (m.have & 6) != 6) || !m.fresh || !m.listed);
    }
    static bool must_squeeze() { return g.diet == diet::Halfway || (g.mods.version && (g.diet == diet::Ready || g.diet == diet::Outdated || g.diet == diet::Mixed)); }
    static bool only_pc() {
        return !must_make() && !must_squeeze() && g.mods.image && g.mods.version && (g.diet == diet::Done) && (g.mods.have & 6) != 6;
    }
    static bool must_install() { // sin el ícono en HOME también falta, aunque la carpeta esté al día
        return !g.st.label.empty() && (!g.st.installed || (!g.st.title_data && !g.mods.version));
    }
    static bool must_shade() { return g.fast.state == rapidos::Ready || g.fast.state == rapidos::Halfway; }
    static bool missing() { return files::left(g.files) != 0; }
    static bool todo() { return must_install() || must_make() || must_squeeze() || must_shade(); }
    static bool can_swap() { return !missing() && !g.st.title_data && (g.fast.state == rapidos::Other || (g.fast.own && g.fast.state == rapidos::Done)); }
    static std::string prepare_button() {
        return missing() ? tr_ui("Enviarlos desde la PC", "Send from computer") : g.diet == diet::Halfway ? tr_ui("Terminar", "Finish") : g.diet == diet::Mixed && must_squeeze() ? tr_ui("Reparar", "Repair") : todo() ? tr_ui("Preparar todo", "Set up everything") : only_pc() ? tr_ui("Agregar lo que falta", "Add what’s missing") : "";
    }
    void press() {
        bool p;
        if (sec == Versions) {
            if (g.ver.empty()) refresh();
            else if (!version_button(p).empty()) install(g.ver[ver]);
        } else if (sec == Character && !job && !prepare_button().empty()) prepare();
        else if (sec == Cover) cover_press();
        else if (sec == Reports) report_press();
        else if (sec == UpdateApp) update_app();
    }

    // ── Portada ──
    static constexpr int AC = 5; // por fila
    static constexpr float AS = 144, AGX = 28, AGY = 46, AX = CX + 44, AY = TOP + 30, AB = BOT - 62;
    float art_x(int i) const { return AX + (i % AC) * (AS + AGX); }
    float art_y(int i) const { return AY + (i / AC) * (AS + AGY) - art_scroll; }
    void load_arts() {
        auto v = std::make_shared<std::vector<cover::Item>>();
        app::run_busy(tr_ui("Buscando portadas…", "Looking for covers…"), [=](const std::atomic<bool>&) { app::set_cancelable(false); *v = cover::list(); }, [=, this] {
            for (auto& a : arts) rd::destroy(a.tex);
            arts.clear();
            for (auto& i : *v) arts.push_back({i.id, i.name, i.img, i.img.empty() ? rd::Tex{} : decode(i.img.data(), i.img.size())});
            art_now = cover::current();
            art = 0;
            for (size_t i = 0; i < arts.size(); i++) if (arts[i].id == art_now) art = i;
        });
    }
    void cover_press() {
        if (art >= (int)arts.size()) return;
        if (!g.st.installed) { app::toast(tr_ui("Primero instala el juego desde Versiones", "Install the game from Versions first")); return; }
        if (arts[art].id == art_now) { app::toast(tr_ui("Es la que tienes puesta", "That’s the one in use")); return; }
        auto err = std::make_shared<std::string>();
        auto it = std::make_shared<cover::Item>(cover::Item{arts[art].id, arts[art].name, arts[art].img});
        app::run_busy(tr_ui("Poniendo la portada…", "Setting the cover…"), [=](const std::atomic<bool>&) { app::set_cancelable(false); cover::apply(*it, *err); }, [=, this] {
            if (!err->empty()) { app::dialog(tr_ui("No se pudo", "Something went wrong"), *err); return; }
            art_now = it->id;
            app::toast(it->id.empty() ? tr_ui("Listo: Zelda queda sin portada", "Done: Zelda has no cover now") : tr_ui("Portada puesta. Si en el HOME sigue la de antes, reinicia la consola.", "Cover set. If HOME still shows the old one, restart the console."));
        });
    }
    void covers() {
        heading(tr_ui("Portada", "Cover"), tr_ui("El ícono de Zelda en el menú HOME.", "Zelda’s icon on the HOME Menu."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        rd::clip_push(CX + 6, TOP + 14, CW - 12, AB - TOP - 14);
        for (int i = 0; i < (int)arts.size(); i++) {
            const float x = art_x(i), y = art_y(i);
            if (y > AB || y + AS + AGY < TOP) continue;
            const bool on = arts[i].id == art_now;
            if (arts[i].tex) rd::image(arts[i].tex, x, y, AS, AS, 14);
            else {
                rd::rect(x, y, AS, AS, 14, T.field);
                rd::line(x + 52, y + 52, x + AS - 52, y + AS - 52, 5, T.sub);
                rd::line(x + AS - 52, y + 52, x + 52, y + AS - 52, 5, T.sub);
            }
            if (on) {
                rd::circle(x + AS - 20, y + 20, 14, T.accent);
                ui::icon(UG_CHECK, x + AS - 20, y + 20, 19, T.on_accent);
            }
            rd::text(arts[i].name, x + AS / 2, y + AS + 10, 18, T.text, rd::Center, AS + 14, i == art);
        }
        if (!arts.empty()) focus.to(art_x(art) - 4, art_y(art) - 4, AS + 8, AS + 8, 17, DT);
        if (in_content && !arts.empty()) focus.draw();
        rd::clip_pop();
        rd::text(std::string(tr_ui("¿Quieres otra? Copia tu JPG o PNG a la SD, en ", "Want another? Copy your JPG or PNG to the SD card, in ")) + cover::kFolder, CX + CW / 2, BOT - 44, 18, T.sub, rd::Center, CW - 60);
    }

    // ── Reportar ──
    // 0-5 qué pasó, 6-7 cuándo, 8 texto, 9 crear.
    struct Box { float x, y, w, h; };
    static Box rep_box(int i) {
        const float x = CX + 32, w = CW - 64, c3 = (w - 32) / 3, c2 = (w - 16) / 2;
        if (i < 6) return {x + (i % 3) * (c3 + 16), TOP + 58 + (i / 3) * 58.f, c3, 46};
        if (i < 8) return {x + (i - 6) * (c2 + 16), TOP + 216, c2, 46};
        if (i == 8) return {x, TOP + 312, w, 54};
        return {CX + 28, BOT - 28 - BH, CW - 56, BH};
    }
    void close_report() {
        report::stop();
        rd::destroy(rep_qr);
        rep_qr = {};
        rep.reset();
    }
    void report_press() {
        if (rep) return;
        if (rep_at < 6) { ans.what = rep_at; return; }
        if (rep_at < 8) { ans.before = rep_at == 7; return; }
        if (rep_at == 8) {
            std::string t;
            if (plat::keyboard(tr_ui("¿Dónde o qué estabas haciendo?", "What were you doing when it happened?"), tr_ui("Por ejemplo: al entrar al bosque", "For example, I was entering the forest."), ans.where, t, 160)) {
                for (auto& c : t) if ((unsigned char)c < 32) c = ' ';
                ans.where = t;
            }
            return;
        }
        if (ans.what < 0) { app::toast(tr_ui("Elige qué pasó", "Select the problem you encountered.")); rep_at = 0; return; }
        auto r = std::make_shared<report::Report>();
        auto err = std::make_shared<std::string>();
        app::run_busy(tr_ui("Juntando los registros…", "Gathering logs…"),
            [=, this](const std::atomic<bool>&) { app::set_cancelable(false); report::make(ans, g.st, g.diet, *r, *err); },
            [=, this] {
                if (!err->empty()) { app::dialog(tr_ui("No se pudo", "Couldn’t switch versions"), *err); return; }
                rep = std::make_unique<report::Report>(std::move(*r));
                rep_err.clear();
                if (report::serve(*rep, rep_url, rep_err)) rep_qr = make_qr(rep_url.c_str());
            });
    }
    void report_input(const Input& in) {
        if (rep) return;
        int row = rep_at < 6 ? rep_at / 3 : rep_at < 8 ? 2 : rep_at - 5, col = rep_at < 6 ? rep_at % 3 : rep_at < 8 ? rep_at - 6 : 0;
        if (in.rep & B_DOWN) row = std::min(4, row + 1);
        if (in.rep & B_UP) row = std::max(0, row - 1);
        if (in.rep & B_RIGHT) col++;
        if (in.rep & B_LEFT) col--;
        col = std::clamp(col, 0, row < 2 ? 2 : row == 2 ? 1 : 0);
        rep_at = row < 2 ? row * 3 + col : row == 2 ? 6 + col : row + 5;
    }
    void reports() {
        if (rep) { report_ready(); return; }
        heading(tr_ui("Reportar", "Report"), tr_ui("Cuéntame qué pasó antes de volver a jugar: solo se guardan las dos últimas partidas.", "Create a report before you play again. GonDog keeps logs for your last two sessions."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        const float x = CX + 32;
        rd::text(tr_ui("¿Qué pasó?", "What happened?"), x, TOP + 22, 20, T.text, rd::Left, 0, true);
        rd::text(tr_ui("¿Cuándo?", "When did it happen?"), x, TOP + 180, 20, T.text, rd::Left, 0, true);
        rd::text(tr_ui("¿Dónde o qué estabas haciendo?", "What were you doing when it happened?"), x, TOP + 276, 20, T.text, rd::Left, 0, true);
        for (int i = 0; i < 8; i++) {
            Box b = rep_box(i);
            ui::chip(b.x, b.y, b.w, b.h, i < 6 ? report::issue_name(i) : i == 6 ? tr_ui("La última vez que jugué", "Most recent session") : tr_ui("La vez anterior", "Session before that"),
                     i < 6 ? ans.what == i : ans.before == (i == 7));
        }
        Box f = rep_box(8);
        rd::rect(f.x, f.y, f.w, f.h, 16, T.field);
        rd::text(ans.where.empty() ? tr_ui("Toca para escribir (opcional)", "Add details (optional)") : ans.where, f.x + 20, f.y + 15, 19, ans.where.empty() ? T.sub : T.text, rd::Left, f.w - 40);
        rd::text(tr_ui("Lleva los registros, los ajustes del juego y el modelo de consola. Nada personal.", "The report includes logs, game settings and your console model. Review the ZIP before sharing it."), x, TOP + 385, 16, T.sub, rd::Left, CW - 64);
        Box b = rep_box(9);
        ui::button(b.x, b.y, b.w, b.h, tr_ui("Crear reporte", "Create report"), UG_PHONE, ans.what >= 0);
        Box o = rep_box(rep_at);
        focus.to(o.x, o.y, o.w, o.h, rep_at == 8 ? 16 : o.h / 2, DT);
        if (in_content) focus.draw();
    }
    void report_ready() {
        heading(tr_ui("Reporte listo", "Report ready"), rep->title);
        const float W = 500, QX = CX + W + 20, QW = CW - W - 20;
        ui::panel(CX, TOP, rep_qr ? W : CW, BOT - TOP, 24);
        float y = TOP + 32, w = (rep_qr ? W : CW) - 64;
        auto step = [&](const char* n, const std::string& t) {
            rd::circle(CX + 50, y + 15, 17, T.accent);
            rd::text(n, CX + 50, y + 3, 18, T.on_accent, rd::Center, 0, true);
            y += std::max(34.f, rd::text_wrap(t, CX + 84, y + 2, 20, T.text, w - 52, 28)) + 20;
        };
        if (rep_qr) {
            step("1", tr_ui("Conecta el celular al mismo Wi-Fi que la consola.", "Connect your phone to the same Wi-Fi network as your Switch."));
            step("2", tr_ui("Escanea el código con la cámara.", "Scan the QR code with your phone."));
            step("3", tr_ui("Descarga el archivo y envíaselo a sthifen, o crea el reporte en GitHub desde la misma página.", "Download the ZIP and send it to sthifen or attach it to a GitHub issue."));
            y += 4;
            if (report::downloads()) {
                rd::circle(CX + 50, y + 15, 17, T.accent);
                ui::icon(UG_CHECK, CX + 50, y + 15, 22, T.on_accent);
                rd::text(tr_ui("Ya se descargó", "Downloaded"), CX + 84, y + 2, 21, T.accent, rd::Left, 0, true);
            } else rd::text(tr_ui("No cierres esta pantalla hasta descargarlo.", "Keep this screen open until the download finishes."), CX + 34, y + 2, 18, warn(), rd::Left, w);
            ui::panel(QX, TOP, QW, BOT - TOP, 24);
            rd::image(rep_qr, QX + 30, TOP + 30, QW - 60, QW - 60, 16);
            rd::text(tr_ui("O abre esta dirección:", "Or enter this address in a browser"), QX + QW / 2, TOP + QW - 10, 17, T.sub, rd::Center, QW - 30);
            size_t s = rep_url.rfind('/');
            rd::text(rep_url.substr(7, s - 7), QX + QW / 2, TOP + QW + 16, 20, T.text, rd::Center, QW - 30, true);
            rd::text(rep_url.substr(s), QX + QW / 2, TOP + QW + 44, 20, T.text, rd::Center, QW - 30, true);
        } else {
            y += rd::text_wrap(rep_err + tr_ui(" Conéctala y crea el reporte otra vez, o saca el archivo de la SD.", " Connect to Wi-Fi and create another report, or copy the ZIP from the SD card."), CX + 32, y, 21, T.text, w, 30) + 14;
        }
        if (!rep->saved.empty()) {
            rd::text(tr_ui("También quedó en la SD:", "Saved on your SD card"), CX + 34, BOT - 74, 16, T.sub);
            rd::text(rep->saved, CX + 34, BOT - 50, 16, T.sub, rd::Left, w);
        }
    }

    // ── Entrada ──
    Hints hints() override {
        if (job) return job->stop ? Hints{} : Hints{{"B", job->pc ? tr_ui("Cancelar", "Cancel") : tr_ui("Pausar", "Pause")}};
        if (box) return {{"B", tr_ui("Salir", "Exit")}};
        if (sec == Reports && rep) return {{"B", tr_ui("Listo", "Ready")}};
        if (!in_content && (sec == Github || sec == Mods)) return {{"+", tr_ui("Salir", "Exit")}};
        if (!in_content) return {{"+", tr_ui("Salir", "Exit")}, {"A", sec == UpdateApp ? tr_ui("Actualizar", "Update") : tr_ui("Entrar", "Open")}};
        bool p;
        std::string l = sec == Versions ? version_button(p) : sec == Character ? prepare_button() : sec == Cover ? tr_ui("Poner", "Use") : sec == Reports ? (rep_at < 8 ? tr_ui("Elegir", "Select") : rep_at == 8 ? tr_ui("Escribir", "Type") : tr_ui("Crear", "Create report")) : "";
        Hints h{{"B", tr_ui("Menú", "Menu")}};
        if (sec == Versions && max_scroll > 1) h.push_back({"R", tr_ui("Leer más", "Read more")});
        if (sec == Character && can_swap()) h.push_back({"X", g.fast.state == rapidos::Other ? tr_ui("Usar los de GonDog", "Use GonDog’s") : tr_ui("Volver a mis shaders", "Restore my shaders")});
        if (!l.empty()) h.push_back({"A", l});
        return h;
    }
    int items() const { return new_app() ? 7 : 6; }
    static float item_y(int i) { return 168 + i * 56.f; }
    static constexpr float LX = CX, LW = 268, LH = 74, DX = CX + LW + 20, DW = CW - LW - 20;
    static float row_y(int i) { return TOP + i * (LH + 10); }
    static constexpr float BH = 54;

    void update(const Input& in) override {
        if (!started) { started = true; refresh(); return; }
        if (job) {
            if (in.down & B_B) job->stop = true;
            if (job->end) finish_job();
            return;
        }
        if (box) {
            if (app::time() - box_t > 0.25f) { box_t = app::time(); box_has = box->pieces(); }
            const bool all = !files::left(box_has);
            if (all) std::this_thread::sleep_for(std::chrono::milliseconds(1500)); // que la página alcance a leerlo
            if (all || (in.down & B_B)) { close_box(); look_again(all); }
            return;
        }
        if (sec >= items()) sec = Versions;
        if (sec == Reports && rep) {
            if (in.down & B_B) { close_report(); return; }
            if (in.tap && in.tx < 300) { close_report(); } else return;
        }
        if ((!in_content && (in.down & B_X)) || (in.tap && ui::hit(in, 40, 120, 240, 46))) {
            const GdLanguage mode = gd_mode == GD_AUTO ? GD_ENGLISH :
                                    gd_mode == GD_ENGLISH ? GD_SPANISH : GD_AUTO;
            const std::string key = mode == GD_AUTO ? "auto" : mode == GD_ENGLISH ? "en" : "es";
            const core::Bytes next(key.begin(), key.end());
            if (!core::write_file(std::string(core::kData) + "/language.txt", next)) {
                app::toast(tr_ui("No se pudo guardar el idioma.", "Could not save your language preference."));
                return;
            }
            gd_mode = mode;
            gd_en = !gd_use_spanish(mode, gd_system_es);
            list_versions(g);
            scroll = 0;
            if (!g.net_err.empty()) g.net_err = tr_ui("No se pudo obtener la lista. Reintenta.", "Could not load the version list. Try again.");
            app::toast(mode == GD_AUTO
                ? tr_ui("Idioma automático. Reinicia Zelda para aplicar el cambio.", "Auto selected. Restart Zelda to update the graphics menu.")
                : tr_ui("Español · Reinicia Zelda para aplicar el idioma", "English selected. Restart Zelda to update the graphics menu."));
            return;
        }
        if (sec == Github) people.load();
        if (sec == Cover && !arts_ready) { arts_ready = true; load_arts(); return; }
        if (in.down & B_PLUS) { app::quit(); return; }
        int n = g.ver.size();
        if (!in_content) {
            if ((in.rep & B_DOWN) && sec < items() - 1) sec++;
            if ((in.rep & B_UP) && sec > 0) sec--;
            if (in.down & (B_A | B_RIGHT)) {
                if (sec == UpdateApp) { if (in.down & B_A) update_app(); }
                else in_content = sec != Github && sec != Mods;
                return;
            }
        } else {
            bool inside = (sec == Reports && !(rep_at == 0 || rep_at == 3 || rep_at == 6 || rep_at > 7)) || (sec == Cover && art % AC);
            if ((in.down & B_B) || ((in.down & B_LEFT) && !inside)) { in_content = false; return; }
            if (sec == Reports) report_input(in);
            if (sec == Cover && !arts.empty()) {
                const int last = (int)arts.size() - 1;
                if ((in.rep & B_LEFT) && art % AC) art--;
                if ((in.rep & B_RIGHT) && art % AC < AC - 1 && art < last) art++;
                if ((in.rep & B_UP) && art >= AC) art -= AC;
                if ((in.rep & B_DOWN) && art / AC < last / AC) art = std::min(last, art + AC);
            }
            if (sec == Versions && n) {
                int o = ver;
                if (in.rep & B_DOWN) ver = std::min(n - 1, ver + 1);
                if (in.rep & B_UP) ver = std::max(0, ver - 1);
                if (o != ver) scroll = 0;
            }
            if (in.down & B_A) { press(); return; }
            if (sec == Character && (in.down & B_X) && can_swap()) { swap_shaders(); return; }
        }
        if (sec == Cover && !arts.empty()) {
            const float top = (art / AC) * (AS + AGY), page = AB - AY;
            art_scroll = ui::approach(art_scroll, std::max(0.f, std::clamp(art_scroll, top + AS + AGY - page, top)), 14, in.dt);
        }
        if (sec == Versions) {
            scroll -= in.ry * 700 * in.dt;
            if (in.down & B_R) scroll = scroll >= max_scroll - 1 ? 0 : scroll + 200;
            if (in.touch_start) drag0 = scroll;
            if (in.dragging && in.sx > DX) scroll = drag0 - (in.ty - in.sy);
            scroll = std::clamp(scroll, 0.f, max_scroll);
            float want = std::clamp(list_scroll, row_y(ver) + LH - BOT, row_y(ver) - TOP);
            list_scroll = ui::approach(list_scroll, std::max(0.f, want), 14, in.dt);
        }
        if (in.tap) {
            for (int i = 0; i < items(); i++)
                if (ui::hit(in, 36, item_y(i), 248, 54)) {
                    sec = i;
                    in_content = false;
                    if (i == UpdateApp) update_app();
                    return;
                }
            if (sec == Versions)
                for (int i = 0; i < n; i++)
                    if (ui::hit(in, LX, row_y(i) - list_scroll, LW, LH)) { ver = i; scroll = 0; in_content = true; return; }
            if (sec == Cover) {
                for (int i = 0; i < (int)arts.size(); i++)
                    if (in.ty > TOP && in.ty < AB && ui::hit(in, art_x(i), art_y(i), AS, AS)) { art = i; in_content = true; cover_press(); return; }
                return;
            }
            if (sec == Reports) {
                for (int i = 0; i < 10; i++) {
                    Box b = rep_box(i);
                    if (ui::hit(in, b.x, b.y, b.w, b.h)) { rep_at = i; in_content = true; report_press(); return; }
                }
                return;
            }
            float x = sec == Versions ? DX : LX, w = sec == Versions ? DW : CW;
            if (sec != Github && sec != Mods && ui::hit(in, x + 28, BOT - 28 - BH, w - 56, BH)) { in_content = true; press(); }
        }
    }
    void finish_job() {
        if (job->th.joinable()) job->th.join();
        const std::string err = job->err;
        const bool fixed = job->fixed, stopped = job->stop, pc = job->pc != nullptr, shaders = job->steps[job->at] == Work::Shade;
        const unsigned skipped = job->skipped;
        if (job->began) {
            g.st = job->after.st;
            g.diet = job->after.diet;
            g.mods = job->after.mods;
            g.fast = job->after.fast;
            g.files = job->after.files;
        }
        job.reset();
        const std::string half = g.diet == diet::Halfway || (fixed && g.diet != diet::Done) ? tr_ui("No abras el juego todavía: vuelve aquí para terminar. ", "Don’t open the game yet: come back here to finish. ") : "";
        if (!err.empty()) app::dialog(pc ? tr_ui("No se pudo agregar", "Could not add extras") : tr_ui("No se pudo terminar", "Could not finish"), half + err);
        else if (stopped && pc) app::toast(tr_ui("Detenido", "Stopped"));
        else if (stopped) app::dialog(tr_ui("En pausa", "Paused"), half.empty() ? tr_ui("Puedes jugar. La próxima vez sigue donde quedó.", "You can play. Next time it continues where it stopped.") : half);
        else if (g.fast.state == rapidos::LowMemory) app::dialog(tr_ui("Falta un paso: los shaders", "One step left: shaders"), memory_note());
        else if (only_pc())
            app::dialog(tr_ui("Listo", "Ready"), tr_ui("Ya puedes jugar. Si quieres las texturas altas y el suelo nítido, faltan dos archivos de tu PC.", "You can play now. If you want the high-resolution textures and the sharp ground, two files from your computer are needed."),
                        {tr_ui("Luego", "Later"), tr_ui("Agregar", "Add")}, [this](int b) { if (b == 1) prepare(); });
        else app::dialog(tr_ui("Listo", "Ready"), (shaders && skipped ? std::to_string(skipped) + tr_ui(" shaders no salieron y quedaron como estaban. ", " shaders couldn’t be made and stayed as they were. ") : std::string()) + tr_ui("Ya puedes jugar. Dentro de Zelda, pulsa + y − a la vez para elegir la calidad.", "You can play now. In Zelda, press + and − together to choose the quality."));
    }
    static const char* memory_note() { return tr_ui("GonDog necesita toda la memoria. Ciérralo, abre cualquier juego manteniendo pulsado R y entra a GonDog desde ese menú.", "GonDog needs full memory access. Close it, hold R while opening any game, and start GonDog from that menu."); }

    // ── Dibujo ──
    void sidebar() {
        ui::panel(24, 24, 272, 672, 28);
        if (!logo) logo = decode(kLogo, sizeof(kLogo));
        rd::image(logo, 52, 52, 64, 64, 14);
        rd::text("GonDog", 132, 50, 28, T.text, rd::Left, 150, true);
        rd::text(std::string("v") + core::kVersion, 133, 86, 16, T.sub, rd::Left, 150);
        rd::rect(42, 122, 236, 40, 16, T.field);
        rd::text(gd_mode == GD_AUTO ? tr_ui("X   Auto (Español)", "X   Auto (English)") : tr_ui("X   Español", "X   English"), 160, 129, 19, T.accent, rd::Center, 222, true);
        pill.step(item_y(sec), DT);
        ui::bar(40, pill.x, 240, 54, in_content ? 0.45f : 1);
        const char* names[] = {tr_ui("Versiones", "Versions"), tr_ui("Preparar", "Prepare"), tr_ui("Portada", "Cover"), "Mods", tr_ui("Reportar", "Report"), "GitHub", tr_ui("Actualizar app", "Update app")};
        const int icons[] = {UG_GRID, UG_SPARK, UG_PHOTO, UG_USER, UG_NEWS, UG_USERS, UG_SPARK};
        for (int i = 0; i < items(); i++) {
            float y = item_y(i);
            ui::icon(icons[i], 68, y + 27, 28, i == sec ? T.text : T.sub);
            rd::text(names[i], 98, y + 14, 20, T.text, rd::Left, 150, i == sec);
            if (i == Character && (missing() || todo())) rd::circle(264, y + 27, 5, warn());
        }
        rd::image(ui::asset("adorno.png"), 48, 566, 224, 17, 0);
        rd::text(tr_ui("Instalada", "Installed"), 48, 592, 16, T.sub);
        rd::text(g.st.label.empty() ? "…" : gd_label(g.st.label), 48, 612, 22, T.text, rd::Left, 224, true);
        if (g.st.edited || !g.st.pending.empty())
            rd::text(g.st.pending.empty() ? tr_ui("Con ajustes propios", "Custom settings") : tr_ui("Cambio a medias", "Version change interrupted"), 48, 644, 15, warn(), rd::Left, 224);
    }
    void heading(const char* a, const std::string& b) {
        rd::text(a, CX, 34, 36, ui::kGold, rd::Left, CW, true);
        rd::text(b, CX + 2, 78, 18, ui::kLight, rd::Left, CW);
    }
    void versions() {
        heading(tr_ui("Versiones", "Versions"), tr_ui("Elige la que quieras y mira qué trae.", "Select a build to see what’s new."));
        bool prim;
        std::string btn = version_button(prim);
        if (g.ver.empty()) {
            ui::panel(CX, TOP, CW, BOT - TOP, 24);
            rd::text(g.net_err.empty() ? tr_ui("Buscando…", "Checking for releases…") : tr_ui("Sin versiones", "No builds found"), CX + 40, TOP + 40, 26, T.text, rd::Left, 0, true);
            rd::text(g.net_err, CX + 40, TOP + 84, 19, T.sub, rd::Left, CW - 80);
            if (!g.net_err.empty()) ui::button(CX + 28, BOT - 28 - BH, CW - 56, BH, btn, UG_SEARCH, true);
            focus.to(CX + 28, BOT - 28 - BH, CW - 56, BH, BH / 2, DT);
            if (in_content) focus.draw();
            return;
        }
        rd::clip_push(LX - 16, TOP - 12, LW + 32, BOT - TOP + 24);
        for (int i = 0; i < (int)g.ver.size(); i++) {
            const Version& v = g.ver[i];
            float y = row_y(i) - list_scroll;
            ui::panel(LX, y, LW, LH, 18);
            if (i == ver) ui::bar(LX + 6, y + 6, LW - 12, LH - 12);
            rd::text(v.name, LX + 20, y + 11, 21, T.text, rd::Left, LW - 70, true);
            rd::text(v.sub, LX + 20, y + 41, 16, v.rel.old ? warn() : T.sub, rd::Left, LW - 70);
            if (v.installed) {
                rd::circle(LX + LW - 32, y + LH / 2, 13, T.accent);
                ui::icon(UG_CHECK, LX + LW - 32, y + LH / 2, 18, T.on_accent);
            }
        }
        focus.to(LX + 6, row_y(ver) - list_scroll + 6, LW - 12, LH - 12, 8, DT);
        if (in_content) focus.draw();
        rd::clip_pop();

        const Version& v = g.ver[ver];
        ui::panel(DX, TOP, DW, BOT - TOP, 24);
        rd::text(v.name, DX + 32, TOP + 24, 30, T.text, rd::Left, DW - 220, true);
        rd::text(v.published ? v.rel.date : tr_ui("Sin publicar", "Unpublished"), DX + DW - 32, TOP + 33, 17, T.sub, rd::Right);
        float top = TOP + 78, bot = BOT - 28 - BH - 18;
        rd::clip_push(DX, top, DW, bot - top);
        float y = top - scroll, y0 = y, w = DW - 64;
        if (v.rel.old) y += rd::text_wrap(tr_ui("Versión vieja: puede fallar.", "This older build may be unstable."), DX + 32, y, 18, warn(), w, 26, rd::Left, true) + 8;
        for (auto& n : v.notes) {
            if (n.kind == 'h') y += rd::text_wrap(n.text, DX + 32, y + 6, 20, T.text, w, 28, rd::Left, true) + 12;
            else if (n.kind == '-') {
                rd::circle(DX + 39, y + 13, 3.5f, T.accent);
                y += rd::text_wrap(n.text, DX + 56, y, 18, T.text, w - 24, 26) + 7;
            } else y += rd::text_wrap(n.text, DX + 32, y, 18, T.sub, w, 26) + 10;
        }
        if (v.notes.empty() && !v.rel.old) rd::text(tr_ui("Sin notas.", "No release notes are available."), DX + 32, y, 18, T.sub);
        max_scroll = std::max(0.f, y - y0 - (bot - top));
        rd::clip_pop();
        if (max_scroll > 1) {
            float h = bot - top, k = h * h / (h + max_scroll);
            rd::rect(DX + DW - 14, top + (h - k) * std::min(1.f, scroll / max_scroll), 4, k, 2, T.faint);
        }
        if (!btn.empty()) ui::button(DX + 28, BOT - 28 - BH, DW - 56, BH, btn, v.best ? UG_SPARK : UG_CHECK, prim);
        else {
            rd::text(tr_ui("Es la que tienes", "Already installed"), DX + DW / 2, BOT - 28 - BH + 14, 19, T.accent, rd::Center, 0, true);
        }
    }
    bool working(float x, float y, float w) {
        if (!job) return false;
        if (job->pc && !job->pc->ready()) {
            rd::text(tr_ui("Falta un paso en tu PC", "Restore extras from your computer"), x, y, 30, T.text, rd::Left, w, true);
            rd::text(tr_ui("1. Abre esto en el navegador de tu PC:", "1. On your computer, open this address in a browser."), x, y + 66, 21, T.text, rd::Left, w);
            rd::rect(x, y + 104, w, 74, 18, T.field);
            rd::text(job->url, x + w / 2, y + 120, 34, T.accent, rd::Center, w - 40, true);
            const bool one = job->pc->names.find(' ') == std::string::npos;
            rd::text((one ? tr_ui("2. Suelta ahí el archivo ", "2. Drop this file there: ") : tr_ui("2. Suelta ahí solo los archivos ", "2. Drop only these files there: ")) + job->pc->names, x, y + 208, 21, T.text, rd::Left, w, true);
            rd::text_wrap(tr_ui("Suéltalos en esa página. NO los copies a la SD: el juego dejaría de abrir. Están en tu PC, en la carpeta romfs.o2n-image original. PC y Switch, en el mismo Wi-Fi.", "Drop them on that page. Do NOT copy them to the SD card, or the game won’t start. They are on your computer, in the original romfs.o2n-image folder. Use the same Wi-Fi for both."), x, y + 254, 18, T.sub, w, 26);
            ui::spinner(x + 14, y + 356, 14, T.accent);
            rd::text(tr_ui("Esperando a tu PC…", "Waiting for files…"), x + 44, y + 344, 19, T.sub);
            return true;
        }
        const size_t at = job->at;
        const Work::Step step = job->steps[at];
        if (job->shown != at) { job->shown = at; job->bar = job->from_t = 0; }
        uint64_t t = job->total, d = job->done;
        float p = t ? std::min(1.f, (float)((double)d / t)) : 0, now = app::time();
        job->bar = ui::approach(job->bar, p, 10, DT);
        if (!job->from_t && d) { job->from_t = now; job->from = d; }
        const bool last = t && d >= t; // ya no hay nada que contar, pero falta guardar
        char pc[16], tm[48];
        snprintf(tm, sizeof(tm), "%s", tr_ui("Calculando el tiempo…", "Estimating time…"));
        snprintf(pc, sizeof(pc), "%d %%", last ? 99 : (int)(p * 100));
        if (last) tm[0] = 0;
        else if (job->from_t && now - job->from_t > 20 && d > job->from) {
            int m = (int)((double)(t - d) * (now - job->from_t) / (d - job->from) / 60) + 1;
            if (m < 60) snprintf(tm, sizeof(tm), tr_ui("Faltan unos %d min", "About %d min left"), m);
            else snprintf(tm, sizeof(tm), tr_ui("Faltan unas %d h %02d min", "About %d h %02d min left"), m / 60, m % 60);
        }
        const char* names[] = {tr_ui("Reparando", "Repairing game files…"), tr_ui("Agregando adicionales", "Adding extras"), tr_ui("Aligerando el juego", "Making the game lighter"), tr_ui("Haciendo los shaders", "Making shaders")};
        rd::text(job->stop ? tr_ui("Pausando…", "Pausing…") : last ? tr_ui("Últimos ajustes…", "Finishing up…") : t ? names[step] : tr_ui("Leyendo el juego…", "Reading the game…"), x, y, 30, T.text, rd::Left, 0, true);
        if (job->steps.size() > 1) rd::text(tr_ui("Paso ", "Step ") + std::to_string(at + 1) + tr_ui(" de ", " of ") + std::to_string(job->steps.size()), x + w, y + 8, 20, T.sub, rd::Right);
        rd::text(last ? tr_ui("Ya casi. Puede tardar un poco: no apagues la consola.", "Almost done. This may take a while: don’t turn off the console.") : step == Work::Shade ? tr_ui("Déjala enchufada y con esta pantalla abierta. Con B pausas y otro día sigue donde quedó.", "Keep it plugged in with this screen open. Press B to pause and continue another day.") : tr_ui("No apagues la consola. Mejor si está cargando.", "Don’t turn off the console. Keep it charging if you can."), x, y + 48, 19, T.sub, rd::Left, w);
        rd::rect(x, y + 120, w, 16, 8, T.field);
        if (job->bar > 0.004f) ui::bar(x, y + 116, std::max(24.f, w * job->bar), 24);
        rd::text(pc, x, y + 154, 22, T.text, rd::Left, 0, true);
        rd::text(tm, x + w, y + 154, 22, T.sub, rd::Right);
        if (step == Work::Shade && t) rd::text(std::to_string(d) + tr_ui(" de ", " of ") + std::to_string(t), x + w / 2, y + 154, 22, T.sub, rd::Center);
        return true;
    }
    // ── El dibujo de la microSD: cada archivo en su carpeta, verde si está y rojo si falta ──
    static void folder(float x, float y, const std::string& name, float& next) {
        const rd::Color in = rd::hex(0xE9B23C), out = rd::hex(0x86541A);
        rd::rect(x, y, 15, 9, 3, out);
        rd::rect(x, y + 4, 34, 24, 4, out);
        rd::rect(x + 2, y + 8, 30, 18, 3, in);
        next = x + 42 + rd::text(name, x + 42, y + 2, 19, T.text, rd::Left, 0, true);
    }
    static void trail(float x, float y, std::initializer_list<const char*> v) {
        size_t i = 0;
        for (const char* n : v) {
            folder(x, y, n, x);
            if (++i < v.size()) rd::text("›", x + 10, y - 1, 22, T.sub, rd::Left, 0, true);
            x += 30;
        }
    }
    static void paper(float& x, float y, const files::Piece& p) {
        const bool ok = p.state == files::Ok;
        const rd::Color c = ok ? T.accent : warn();
        const float w = rd::text_w(p.name(), 18, true) + 52;
        rd::rect(x, y, w, 32, 4, rd::hex(0xF8EBCB));
        rd::stroke(x, y, w, 32, 4, ok ? 1.5f : 2.5f, c);
        if (ok) ui::icon(UG_CHECK, x + 20, y + 16, 20, c);
        else { rd::line(x + 14, y + 10, x + 26, y + 22, 3, c); rd::line(x + 26, y + 10, x + 14, y + 22, 3, c); }
        rd::text(p.name(), x + 38, y + 3, 18, c, rd::Left, 0, true);
        x += w + 10;
    }
    void tree(float x, float y, const std::vector<files::Piece>& v) {
        const std::string home = files::home(g.st.folder), dir = home.substr(home.rfind('/') + 1), up = std::to_string(core::kGameUpdate);
        // la tarjeta
        const rd::Color card = rd::hex(0x3A2110);
        rd::rect(x + 4, y - 4, 26, 38, 5, card);
        rd::rect(x, y + 6, 14, 28, 4, card);
        for (int i = 0; i < 4; i++) rd::rect(x + 9 + i * 5, y, 3, 8, 1, rd::hex(0xF7CD60));
        rd::text("microSD", x + 42, y + 2, 19, T.text, rd::Left, 0, true);
        rd::text("›", x + 124, y - 1, 22, T.sub, rd::Left, 0, true);
        trail(x + 146, y, {"switch", "ounce2nx", "games", dir.c_str()});
        const float tx = x + 15, ix = x + 44;
        rd::line(tx, y + 42, tx, y + 226, 2, T.line);
        auto row = [&](float ry, std::initializer_list<const char*> path, const char* part) {
            rd::line(tx, ry + 14, ix - 8, ry + 14, 2, T.line);
            float px = ix;
            if (path.size()) { trail(ix, ry, path); ry += 35; px += 8; }
            for (auto& p : v) if (p.path.find(part) != std::string::npos) paper(px, ry, p);
            return px;
        };
        row(y + 52, {"updates", up.c_str(), "exefs"}, "/exefs/");
        row(y + 134, {"updates", up.c_str(), "romfs.o2n-image"}, "/romfs.o2n-image/");
        const float after = row(y + 212, {}, "shaders.pack");
        for (auto& p : v) if (p.path == "movies.pack" && p.state != files::Ok) { float px = after; paper(px, y + 212, p); }
    }
    void files_screen(float x, float y, float w) {
        const auto& v = box ? box_has : g.files;
        const size_t n = files::left(v);
        const std::string count = n == 1 ? tr_ui("Falta 1 archivo", "1 file missing") : (gd_en ? "" : "Faltan ") + std::to_string(n) + tr_ui(" archivos", " files missing");
        if (box) {
            rd::text(tr_ui("Ábrelo en el navegador de tu PC:", "Open this in your computer’s browser:"), x, y - 4, 21, T.text, rd::Left, w, true);
            rd::rect(x, y + 28, w, 54, 14, T.field);
            rd::text(box_url, x + w / 2, y + 36, 30, T.accent, rd::Center, w - 40, true);
            rd::text(tr_ui("Suelta ahí la carpeta de tu juego. Cada archivo se guarda solo donde va.", "Drop your game folder there. Each file is saved in the right place."), x, y + 92, 19, T.sub, rd::Left, w);
        } else {
            rd::text(count, x, y, 30, T.text, rd::Left, w, true);
            bool bad = false;
            std::string why = tr_ui("Son de tu propia copia del juego. Van aquí, con estos nombres:", "They come from your own copy of the game. They go here, with these names:");
            for (auto& p : v) if (p.state == files::Bad) { why = p.why; bad = true; break; }
            rd::text(why, x, y + 48, 19, bad ? warn() : T.sub, rd::Left, w);
        }
        tree(x, y + (box ? 138 : 104), v);
        if (box) {
            const float by = BOT - 46;
            const std::string now = box->now();
            ui::spinner(x + 14, by + 12, 12, T.accent);
            char mb[32];
            snprintf(mb, sizeof(mb), "%.1f GB", box->got / 1073741824.0);
            rd::text(now.empty() ? tr_ui("Esperando a tu PC, en el mismo Wi-Fi…", "Waiting for your computer, on the same Wi-Fi…") : tr_ui("Recibiendo ", "Receiving ") + now + " · " + mb, x + 42, by, 19, T.sub, rd::Left, w - 260);
            rd::text(count, x + w, by, 19, warn(), rd::Right, 0, true);
        }
    }
    void character() {
        heading(tr_ui("Preparar el juego", "Set up the game"), tr_ui("Un botón hace todo lo que falta, y nada más.", "One button does everything that’s left, and nothing else."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        float x = CX + 40, y = TOP + 30, w = CW - 80;
        if (working(x, y, w)) return;
        const std::string l = prepare_button();
        if (g.st.label.empty()) { ui::spinner(CX + CW / 2, TOP + 200, 18, T.accent); return; }
        if (missing()) files_screen(x, y, w);
        else {
            const mods::Info& m = g.mods;
            const bool light = g.diet == diet::Done || g.diet == diet::Outdated, lost = light && (m.have & 6) != 6, low = g.fast.state == rapidos::LowMemory;
            std::string a = tr_ui("Listo", "Ready"), b = tr_ui("Dentro de Zelda, pulsa + y − a la vez para elegir la calidad y los extras.", "In Zelda, press + and − together to choose the quality and extras.");
            if (g.diet == diet::InTitle) b = tr_ui("Tienes el juego en un solo NSP: ya viene preparado.", "Your game is a single NSP: it is already set up.");
            else if (g.diet == diet::Halfway) { a = tr_ui("Falta terminar", "Not finished yet"); b = tr_ui("Se cortó a la mitad. Termínalo antes de abrir el juego.", "It was interrupted. Finish it before opening the game."); }
            else if (g.diet == diet::Mixed) { a = tr_ui("Hay archivos revueltos", "Some files are mixed"); b = tr_ui("Unos son de antes de comprimir y otros de después: así el juego no abre. Se repara aquí, sin PC.", "Some are from before compression and others from after, so the game won’t start. GonDog can fix it here, without a computer."); }
            else if (todo()) { a = tr_ui("Falta preparar", "Setup needed"); b = tr_ui("Lo que ya está hecho no se repite.", "Steps already done are not repeated."); }
            else if (low) { a = tr_ui("Falta un paso: los shaders", "One step left: shaders"); b = memory_note(); }
            else if (only_pc()) { a = tr_ui("Ya puedes jugar", "You can play now"); b = tr_ui("Las texturas altas y el suelo se borraron al aligerar. Se agregan con tu PC, por Wi-Fi.", "High-resolution textures and the ground were removed to make the game lighter. Add them from your computer over Wi-Fi."); }
            rd::text(a, x, y, 30, a == tr_ui("Listo", "Ready") ? T.accent : T.text, rd::Left, w, true);
            rd::text_wrap(b, x, y + 44, 19, T.sub, w, 25);
            struct Row { const char* name; int is; std::string note; }; // 2 listo, 1 falta, 0 no se puede aún
            const auto have = [&](unsigned k) { return m.have & k ? 2 : 1; };
            const uint32_t n = g.fast.need;
            const Row rows[] = {
                {tr_ui("Archivos del juego", "Game files"), 2, ""},
                {tr_ui("Versión del port", "Port version"), must_install() ? 1 : 2, ""},
                {tr_ui("Jugar con Malon", "Play as Malon"), have(mods::Malon), ""},
                {tr_ui("Link con texturas altas", "High-resolution Link"), have(mods::Hd), lost && !(m.have & mods::Hd) ? tr_ui("Con tu PC", "With computer") : ""},
                {tr_ui("Suelo nítido", "Sharp ground"), have(mods::Floor), lost && !(m.have & mods::Floor) ? tr_ui("Con tu PC", "With computer") : ""},
                {tr_ui("Juego más ligero", "Lighter game"), g.diet == diet::Done || g.diet == diet::InTitle || g.diet == diet::NotNeeded ? 2 : 1, g.diet == diet::Outdated ? tr_ui("Hay una mejora", "Update available") : ""},
                {tr_ui("Shaders rápidos", "Fast shaders"), g.fast.state == rapidos::Done || g.fast.state == rapidos::Other ? 2 : 1,
                 g.fast.state == rapidos::Other ? tr_ui("Tienes otros", "Using yours") : low ? tr_ui("Falta memoria", "Low memory") : g.fast.state == rapidos::Halfway ? tr_ui("Faltan ", "Missing: ") + std::to_string(n) : n && n < g.fast.total ? tr_ui("Actualizar ", "Update ") + std::to_string(n) : g.fast.failed ? std::to_string(g.fast.failed) + (g.fast.failed == 1 ? tr_ui(" usa el original", " uses the original") : tr_ui(" usan el original", " use the original")) : ""},
            };
            for (int i = 0; i < 7; i++) {
                const float ly = y + 106 + i * 38;
                const Row& r = rows[i];
                if (r.is == 2) ui::icon(UG_CHECK, x + 14, ly + 14, 24, T.accent);
                else rd::circle(x + 14, ly + 14, 6, warn());
                rd::text(r.name, x + 42, ly, 20, T.text, rd::Left, w - 260);
                rd::text(!r.note.empty() ? r.note : r.is == 2 ? tr_ui("Listo", "Ready") : tr_ui("Falta", "Missing"), x + w, ly + 2, 18, r.is == 2 ? T.sub : warn(), rd::Right, 220);
            }
        }
        if (l.empty() || box) return;
        ui::button(CX + 28, BOT - 28 - BH, CW - 56, BH, l, missing() ? UG_LINK : UG_SPARK, true);
        focus.to(CX + 28, BOT - 28 - BH, CW - 56, BH, BH / 2, DT);
        if (in_content) focus.draw();
    }
    void mods_soon() {
        heading("Mods", tr_ui("Más formas de cambiar tu juego.", "Customize your game with community mods."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        const float x = CX + 40, y = TOP + 36, w = CW - 80;
        rd::text(tr_ui("Próximamente", "Coming soon"), x, y, 34, T.accent, rd::Left, w, true);
        rd::text_wrap(tr_ui("Aquí podrás poner mods hechos por la comunidad, como otros personajes.", "You’ll be able to add community mods here, such as other characters."), x, y + 62, 21, T.text, w, 30);
        rd::text_wrap(tr_ui("Mientras tanto, en Preparar ya puedes jugar con Malon.", "For now, you can play as Malon: go to Prepare."), x, y + 128, 19, T.sub, w, 28);
    }
    void github() {
        heading("GitHub", tr_ui("Quiénes lo hacen y dónde está el código.", "Meet the team and browse the source code."));
        const float W = 580, QX = CX + W + 20, QW = CW - W - 20;
        ui::panel(CX, TOP, W, BOT - TOP, 24);
        ui::panel(QX, TOP, QW, BOT - TOP, 24);
        if (!qr) qr = make_qr(core::kRepo);
        rd::image(qr, QX + 40, TOP + 40, QW - 80, QW - 80, 16);
        rd::text(tr_ui("Abrir en el celular", "Open on your phone"), QX + QW / 2, TOP + QW - 18, 20, T.text, rd::Center, QW - 40, true);
        rd::text("github.com/sthifen/", QX + QW / 2, TOP + QW + 18, 17, T.sub, rd::Center, QW - 30);
        rd::text("Oot-GonDog", QX + QW / 2, TOP + QW + 41, 17, T.sub, rd::Center, QW - 30);
        std::lock_guard<std::mutex> lk(people.mu);
        if (people.list.empty()) {
            if (people.err.empty()) ui::spinner(CX + W / 2, TOP + 220, 18, T.accent);
            else rd::text_wrap(people.err, CX + 32, TOP + 32, 19, T.sub, W - 64);
            return;
        }
        float y = TOP + 22;
        int shown = 0, rest = 0;
        for (int team = 1; team >= 0; team--) {
            rd::text(team ? "Oot-GonDog" : tr_ui("Ounce2NX, la base", "Based on Ounce2NX"), CX + 32, y, 17, T.sub, rd::Left, 0, true);
            y += 32;
            for (auto& p : people.list) {
                if (p.who.team != (bool)team) continue;
                if (++shown > 6) { rest++; continue; }
                if (p.ready) { p.tex = decode(p.img.data(), p.img.size()); p.ready = false; core::Bytes().swap(p.img); }
                if (p.tex) rd::image(p.tex, CX + 32, y, 48, 48, 24);
                else { rd::circle(CX + 56, y + 24, 24, T.field); ui::icon(UG_USER, CX + 56, y + 24, 26, T.sub); }
                rd::text(p.who.login, CX + 96, y + 10, 21, T.text, rd::Left, 280, true);
                if (p.who.commits) rd::text(std::to_string(p.who.commits) + tr_ui(tr_ui(" cambios", " changes"), p.who.commits == 1 ? " commit" : " commits"), CX + W - 32, y + 12, 17, T.sub, rd::Right);
                y += 60;
            }
            y += 10;
        }
        if (rest) rd::text(tr_ui("y ", "and ") + std::to_string(rest) + tr_ui(" más", " more"), CX + 96, y - 4, 17, T.sub);
    }
    void draw(float) override {
        sidebar();
        if (sec == Character) character();
        else if (sec == Cover) covers();
        else if (sec == Mods) mods_soon();
        else if (sec == Reports) reports();
        else if (sec == Github) github();
        else if (sec == UpdateApp) {
            heading(tr_ui("Actualizar app", "Update app"), tr_ui("Hay una versión más nueva de GonDog. Se cierra y se vuelve a abrir sola.", "A newer version of GonDog is available. It closes and opens again by itself."));
        } else versions();
    }
};
} // namespace

Screen* make_home_screen() { return new Home; }
