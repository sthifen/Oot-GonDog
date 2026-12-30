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
#include "icons.hpp"
#include "lan.hpp"
#include "logo.inc"
#include "net.hpp"
#include "report.hpp"
#include "qrcodegen.h"

using ui::T;

namespace {
constexpr float DT = 1 / 60.f;
constexpr float CX = 328, CW = 920, TOP = 116, BOT = 628; // área de la derecha
enum Section { Versions, Character, Mods, Reports, Github, UpdateApp };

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
    core::trace(tr_ui("revisar texturas", "Check textures"));
    m.diet = m.st.title_data ? diet::InTitle : diet::check(m.st.folder);
    core::trace(tr_ui("revisar personaje", "Check character files"));
    m.mods = {};
    if (m.st.title_data) m.mods.have = title::has_data(2) ? 7 : 0;
    else m.mods = mods::check(m.st.folder, m.diet);
}
void load_local(Model& m) {
    core::trace(tr_ui("leer version instalada", "Read installed version"));
    m.st = core::status();
    look(m);
    core::trace(tr_ui("armar lista", "Build version list"));
    list_versions(m);
    core::trace(tr_ui("lista completa", "Version list ready"));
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

// ───────── Compresión en marcha ─────────
struct Compress {
    std::atomic<uint64_t> done{0}, total{0};
    std::atomic<bool> stop{false}, end{false};
    const bool character, squeeze; // crear Personaje, comprimir, o las dos en ese orden
    std::atomic<bool> second{false}, fixing{false};
    diet::Result res;
    mods::Result made;
    bool fixed = false; // las partes estaban revueltas y ya no: falta comprimir antes de jugar
    Model after; // cómo quedó
    std::thread th;
    float t0 = app::time(), bar = 0;
    std::shared_ptr<lan::Source> pc; // las texturas enteras, desde el navegador de una PC
    std::string url;
    Compress(bool make, bool diet_too, bool from_pc = false) : character(make), squeeze(diet_too) {
        if (from_pc && !(pc = lan::open(g.st.folder, stop, url, made.err))) { end = true; return; }
        std::string f = g.st.folder;
        diet::State d = g.diet;
        th = std::thread([this, f, d0 = d] {
            diet::State d = d0;
            if (d == diet::Mixed) {
                core::trace(tr_ui("reparar", "Repair"));
                fixing = true;
                diet::Result r = diet::repair(f, done, total, stop);
                core::trace((tr_ui("reparar: ", "Repair — ") + std::to_string(r.rc) + ", " + std::to_string(r.cut) + " " + r.err).c_str());
                fixed = r.rc == 0;
                fixing = false;
                done = total = 0;
                if (!fixed) { made.rc = r.rc; made.err = r.err; }
                else d = diet::check(f);
            }
            if (pc) {
                title::begin_work();
                while (!stop && !pc->ready()) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                title::end_work();
                if (stop) { made.rc = 1; end = true; return; }
            }
            if (character && d != diet::Mixed) made = mods::run(f, d, done, total, stop, pc);
            if (pc) pc->finish(made.rc == 0 && made.err.empty() ? tr_ui("Listo. Ya puedes cerrar esta página.", "Transfer complete. You can close this page.") : made.rc == 1 ? tr_ui("Se detuvo en la Switch.", "Transfer canceled on your Switch.") : made.err);
            if (squeeze && (!character || made.rc == 0)) {
                done = total = 0;
                second = character;
                res = diet::run(f, done, total, stop);
                // La compresión cambia la tabla de tamaños: los de Personaje se ajustan a la nueva.
                if (res.rc == 0) {
                    core::trace(tr_ui("ajustar adicionales", "Check extras"));
                    std::string e = mods::reseal(f);
                    if (!e.empty()) core::trace((tr_ui("ajustar adicionales: ", "Check extras — ") + e).c_str());
                }
            }
            after.st = core::status();
            look(after);
            core::trace(tr_ui("trabajo terminado", "Finished"));
            end = true;
        });
    }
    ~Compress() {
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
    std::unique_ptr<Compress> job;
    // Reportar
    report::Answers ans;
    std::unique_ptr<report::Report> rep;
    std::string rep_url, rep_err;
    rd::Tex rep_qr;
    int rep_at = 0;

    ~Home() override {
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
                core::trace(tr_ui("leer esta app", "Read app version"));
                core::Bytes b;
                if (!app::self_path().empty() && core::read_file(app::self_path(), b)) m->self_sha = core::sha_hex(b.data(), b.size());
                const char* url = core::kReleases;
#ifndef __SWITCH__
                if (const char* e = getenv("GONDOG_RELEASES")) url = e;
#endif
                core::trace(tr_ui("preguntar a GitHub", "Check GitHub for releases"));
                HttpResult r = http_get(url, &cancel, 30);
                core::trace(r.ok ? tr_ui("GitHub respondio", "GitHub responded") : (tr_ui("GitHub fallo: ", "GitHub request failed. ") + r.error).c_str());
                if (!r.ok && r.status >= 400 && !cancel) {
                    const char* copy = core::kReleasesCopy;
#ifndef __SWITCH__
                    if (const char* e = getenv("GONDOG_COPY")) copy = e;
#endif
                    HttpResult c = http_get(copy, &cancel, 30);
                    core::trace(c.ok ? tr_ui("la copia respondio", "Release mirror responded") : (tr_ui("la copia fallo: ", "Release mirror request failed. ") + c.error).c_str());
                    if (c.ok) r = std::move(c);
                    else if (r.status == 403 || r.status == 429) r.error = tr_ui("GitHub limitó las consultas de tu red. Prueba en una hora o con otra red.", "GitHub has temporarily limited requests from this network. Try again in an hour or switch networks.");
                }
                app::set_cancelable(false);
                if (!r.ok) m->net_err = r.error;
                else core::parse_releases(r.body, m->rel, m->net_err);
                load_local(*m);
            },
            [=, this] {
                core::trace(tr_ui("mostrar", "Show home screen"));
                g = *m;
                select_best();
                if (!g.st.pending.empty())
                    app::dialog(tr_ui("Un cambio quedó a medias", "Version change interrupted"), tr_ui("Puedo dejar el juego como estaba antes.", "Restore the previous version of Zelda?"), {tr_ui("Luego", "Later"), tr_ui("Restaurar", "Restore")},
                                [this](int b) { if (b == 1) restore(g.st.pending, tr_ui("Todo quedó como antes", "Previous version restored")); });
                else if (g.diet == diet::Halfway)
                    app::dialog(tr_ui("Se cortó a la mitad", "Setup interrupted"), tr_ui("No abras el juego todavía: hay que terminarla.", "Finish preparing Zelda before you start the game."), {tr_ui("Luego", "Later"), tr_ui("Terminar", "Finish")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (g.diet == diet::Mixed && g.mods.version)
                    app::dialog(tr_ui("El juego no va a abrir así", "Zelda won’t start"), tr_ui("Hay archivos de antes y de después de comprimir revueltos, y así el juego no abre. Se arregla aquí, sin PC.", "The SD card contains a mix of original and compressed files. Select Repair to fix them on your Switch. You won’t need a computer."), {tr_ui("Luego", "Later"), tr_ui("Reparar", "Repair")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (!g.st.was.empty()) changed_outside();
                else if (g.st.new_packs) warn_packs(nullptr);
                else if (new_app())
                    app::dialog(tr_ui("Hay una versión nueva de GonDog", "GonDog update available"), tr_ui("La actualización oficial sustituye esta copia y podría quitar el selector de idioma.", "The official update will replace this copy of GonDog and restart the app. You may lose the language selector."),
                                {tr_ui("Luego", "Later"), tr_ui("Actualizar", "Update")}, [this](int b) { if (b == 1) update_app(); });
                else if (must_make() || must_squeeze())
                    app::dialog(tr_ui("Falta preparar el juego", "Prepare Zelda for play"), tr_ui("Agrega los adicionales y hace que use menos memoria. Tus partidas no se tocan.", "Select Prepare to add extras and reduce memory use. Your save data won’t change."),
                                {tr_ui("Luego", "Later"), tr_ui("Preparar", "Prepare")}, [this](int b) { if (b == 1) prepare(); });
                else announce();
            });
    }
    // Las versiones de prueba de Ounce2NX usan el mismo título y la misma carpeta: una reemplaza a la otra.
    void changed_outside() {
        const core::Release* old = nullptr;
        for (auto& r : g.rel)
            if (!g.st.was_tag.empty() && r.tag == g.st.was_tag) old = &r;
        app::dialog(tr_ui("Otro programa cambió Zelda", "Zelda’s version has changed"),
                    tr_ui("Tenías ", "Another app replaced ") + gd_label(g.st.was) + tr_ui(" y ahora hay ", " with ") + (g.st.label == "Otra versión" ? tr_ui("otra versión, quizás una de Ounce2NX.", "another build, possibly from Ounce2NX.") : gd_label(g.st.label) + ".") +
                        (old ? tr_ui(" ¿La pongo otra vez? La actual se guarda.", " GonDog will back up the current build if you switch back.") : ""),
                    {tr_ui("Dejar la actual", "Keep this build"), old ? tr_ui("Volver a ", "Restore ") + gd_label(old->name) : tr_ui("Ver versiones", "View versions")}, [this, r = old ? *old : core::Release{}](int b) {
                        if (b == 0) { core::accept_change(); g.st.was.clear(); }
                        else if (r.tag.empty()) { sec = Versions; in_content = true; }
                        else change(gd_label(r.name) + tr_ui(" instalada", " installed"), [r](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    void warn_packs(std::function<void()> go) {
        app::dialog(tr_ui("Tus shaders son de otra versión", "Incompatible shaders"),
                    tr_ui("El Ounce2NX normal no sabe hacer los de Zelda. Hazlos con la versión para Zelda (arthur-moebios).", "Rebuild the shaders with the Zelda edition of Ounce2NX by arthur-moebios. The standard edition can’t build shaders for Zelda."),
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
    void change(const std::string& msg, Job work) {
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
                load_local(*m);
            },
            [=, this] {
                g = *m;
                ver = std::clamp(ver, 0, std::max(0, (int)g.ver.size() - 1));
                for (size_t i = 0; i < g.ver.size(); i++)
                    if (*ok && g.ver[i].installed) ver = i;
                if (!*ok) {
                    if (*err == tr_ui("Cancelado.", "Canceled.")) app::toast(*err);
                    else app::dialog(tr_ui("No se pudo", "Couldn’t switch versions"), *err);
                } else if (must_make() || must_squeeze()) {
                    app::dialog(msg, tr_ui("Falta prepararlo: agrega los adicionales y hace que use menos memoria.", "Prepare Zelda to add extras and reduce memory use."), {tr_ui("Ahora no", "Not now"), tr_ui("Preparar", "Prepare")},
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
        if (g.st.folder.empty()) {
            app::dialog(tr_ui("Falta el juego", "Game not found"), tr_ui("Primero necesitas tener el juego funcionando con tu propia copia.", "Set up your copy of Zelda and make sure it runs before switching versions."));
            return;
        }
        app::dialog((v.installed ? tr_ui("Reponer ajustes de ", "Reset settings for ") : tr_ui("Instalar ", "Install ")) + v.name,
                    std::string(v.rel.old ? tr_ui("Es una versión vieja y puede fallar. ", "This older build may crash. ") : "") + tr_ui("Tus partidas no se tocan.", "Your save data won’t change."),
                    {tr_ui("Cancelar", "Cancel"), v.installed ? tr_ui("Reponer", "Reset") : tr_ui("Instalar", "Install")}, [this, v](int b) {
                        if (b != 1) return;
                        if (!v.published) restore(v.backup, v.name + tr_ui(" instalada", " installed"));
                        else change(v.name + tr_ui(" instalada", " installed"), [r = v.rel](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    void prepare() {
        const bool pc = only_pc(), make = pc || must_make() || g.diet == diet::Mixed, squeeze = must_squeeze();
        sec = Character;
        in_content = true;
        if (!pc && !make && !squeeze) return;
        auto go = [=, this] { job = std::make_unique<Compress>(make, squeeze, pc); };
        if (g.diet != diet::Ready || !squeeze) { go(); return; }
        app::dialog(tr_ui("Preparar el juego", "Prepare Zelda"), tr_ui("Al final comprime las texturas, y eso no se deshace desde aquí. Guarda antes en tu PC una copia de romfs.o2n-image.", "Back up the romfs.o2n-image folder on your computer before you continue. GonDog can’t undo texture compression."),
                    {tr_ui("Ahora no", "Not now"), tr_ui("Preparar", "Prepare")}, [go](int b) { if (b == 1) go(); });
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
    static std::string prepare_button() {
        return g.diet == diet::Halfway ? tr_ui("Terminar", "Finish") : g.diet == diet::Mixed && must_squeeze() ? tr_ui("Reparar", "Repair") : must_make() || must_squeeze() ? tr_ui("Preparar", "Prepare") : only_pc() ? tr_ui("Agregar lo que falta", "Restore missing extras") : "";
    }
    void press() {
        bool p;
        if (sec == Versions) {
            if (g.ver.empty()) refresh();
            else if (!version_button(p).empty()) install(g.ver[ver]);
        } else if (sec == Character && !job && !prepare_button().empty()) prepare();
        else if (sec == Reports) report_press();
        else if (sec == UpdateApp) update_app();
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
        if (sec == Reports && rep) return {{"B", tr_ui("Listo", "Done")}};
        if (!in_content && (sec == Github || sec == Mods)) return {{"+", tr_ui("Salir", "Exit")}};
        if (!in_content) return {{"+", tr_ui("Salir", "Exit")}, {"A", sec == UpdateApp ? tr_ui("Actualizar", "Update") : tr_ui("Entrar", "Open")}};
        bool p;
        std::string l = sec == Versions ? version_button(p) : sec == Character ? prepare_button() : sec == Reports ? (rep_at < 8 ? tr_ui("Elegir", "Select") : rep_at == 8 ? tr_ui("Escribir", "Type") : tr_ui("Crear", "Create report")) : "";
        Hints h{{"B", tr_ui("Menú", "Menu")}};
        if (sec == Versions && max_scroll > 1) h.push_back({"R", tr_ui("Leer más", "Read more")});
        if (!l.empty()) h.push_back({"A", l});
        return h;
    }
    int items() const { return new_app() ? 6 : 5; }
    static float item_y(int i) { return i == UpdateApp ? 486 : 170 + i * 62.f; }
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
        if (sec >= items()) sec = Versions;
        if (sec == Reports && rep) {
            if (in.down & B_B) { close_report(); return; }
            if (in.tap && in.tx < 300) { close_report(); } else return;
        }
        if ((in.down & B_X) || (in.tap && ui::hit(in, 40, 120, 240, 46))) {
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
            ver = std::clamp(ver, 0, std::max(0, (int)g.ver.size() - 1));
            scroll = 0;
            if (!g.net_err.empty()) g.net_err = tr_ui("No se pudo obtener la lista. Reintenta.", "Could not load the version list. Try again.");
            app::toast(mode == GD_AUTO
                ? tr_ui("Idioma automático. Reinicia Zelda para aplicar el cambio.", "Auto selected. Restart Zelda to update the graphics menu.")
                : tr_ui("Español · Reinicia Zelda para aplicar el idioma", "English selected. Restart Zelda to update the graphics menu."));
            return;
        }
        if (sec == Github) people.load();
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
            bool inside = sec == Reports && !(rep_at == 0 || rep_at == 3 || rep_at == 6 || rep_at > 7);
            if ((in.down & B_B) || ((in.down & B_LEFT) && !inside)) { in_content = false; return; }
            if (sec == Reports) report_input(in);
            if (sec == Versions && n) {
                int o = ver;
                if (in.rep & B_DOWN) ver = std::min(n - 1, ver + 1);
                if (in.rep & B_UP) ver = std::max(0, ver - 1);
                if (o != ver) scroll = 0;
            }
            if (in.down & B_A) { press(); return; }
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
        diet::Result r = job->res;
        mods::Result c = job->made;
        const bool fixed = job->fixed, character = job->character, both = character && job->squeeze;
        if (!job->after.st.label.empty()) { // vacío: ni siquiera empezó
            g.st = job->after.st;
            g.diet = job->after.diet;
            g.mods = job->after.mods;
        }
        job.reset();
        if (character) {
            if (c.rc < 0 && both) app::dialog(tr_ui("No se pudo preparar", "Setup failed"), c.err + tr_ui(" No se comprimió nada: no has perdido nada.", " GonDog didn’t compress any files."));
            else if (c.rc < 0) app::dialog(tr_ui("No se pudo agregar", "Couldn’t add extras"), c.err);
            else if (fixed && (c.rc == 1 || r.rc == 1)) app::dialog(tr_ui("Falta terminar", "Setup incomplete"), tr_ui("No abras el juego todavía: vuelve a pulsar Preparar para terminar.", "Finish setup in Extras before you start Zelda."));
            else if (c.rc == 1) app::toast(tr_ui("Detenido. Puedes seguir cuando quieras.", "Setup paused. You can resume it at any time."));
            else if (both && r.rc < 0)
                app::dialog(tr_ui("No se pudo terminar", "Couldn’t finish setup"), (g.diet == diet::Halfway ? tr_ui("No abras el juego todavía: vuelve aquí para terminar. ", "Finish setup in GonDog before you start Zelda. ") : "") + r.err);
            else if (both && r.rc == 1) app::dialog(tr_ui("En pausa", "Paused"), tr_ui("Puedes jugar. La próxima vez sigue donde quedó.", "You can play Zelda now and finish setup later."));
            else if (!c.err.empty()) app::dialog(tr_ui("Esos no sirven", "These files can’t be used"), c.err);
            else if (only_pc())
                app::dialog(tr_ui("Malon ya está", "Malon is available"), tr_ui("Faltan las texturas altas y el suelo nítido: se borraron de la SD al comprimir. Se pueden agregar desde aquí.", "To restore Link’s high-resolution textures and sharper ground textures, you’ll need the original files on your computer."),
                            {tr_ui("Luego", "Later"), tr_ui("Agregar", "Restore extras")}, [this](int b) { if (b == 1) prepare(); });
            else app::dialog(tr_ui("Listo", "Done"), tr_ui("Ya puedes jugar. Dentro de Zelda, pulsa + y − a la vez para elegirlos.", "Zelda is ready. Press + and − together in the game, then go to Character to select your extras."));
            return;
        }
        if (r.rc < 0)
            app::dialog(tr_ui("No se pudo terminar", "Couldn’t finish setup"),
                        (g.diet == diet::Halfway ? tr_ui("No abras el juego todavía: vuelve aquí para terminar. ", "Finish setup in GonDog before you start Zelda. ") : "") + r.err);
        else if (r.rc == 1) app::dialog(tr_ui("En pausa", "Paused"), tr_ui("Puedes jugar. La próxima vez sigue donde quedó.", "You can play Zelda now and finish setup later."));
        else if (!r.cut) app::toast(r.lights ? tr_ui("Luz de ", "Optimized lighting in ") + std::to_string(r.lights) + tr_ui(" zonas aligerada", r.lights == 1 ? " area" : " areas") : std::string(tr_ui("Listo", "Done")));
        else app::toast(tr_ui("De ", "Texture size reduced from ") + std::to_string(r.before >> 20) + tr_ui(" a ", " MB to ") + std::to_string(r.after >> 20) + " MB");
    }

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
        const char* names[] = {tr_ui("Versiones", "Versions"), tr_ui("Adicionales", "Extras"), "Mods", tr_ui("Reportar", "Report"), "GitHub", tr_ui("Actualizar app", "Update app")};
        const int icons[] = {UG_GRID, UG_SPARK, UG_USER, UG_NEWS, UG_USERS, UG_SPARK};
        for (int i = 0; i < items(); i++) {
            float y = item_y(i);
            ui::icon(icons[i], 68, y + 27, 28, i == sec ? T.text : T.sub);
            rd::text(names[i], 98, y + 14, 20, T.text, rd::Left, 150, i == sec);
            if (i == Character && !prepare_button().empty()) rd::circle(264, y + 27, 5, warn());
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
            rd::text((one ? tr_ui("2. Suelta ahí el archivo ", "2. Drag file ") : tr_ui("2. Suelta ahí solo los archivos ", "2. Drag files ")) + job->pc->names + tr_ui("", " onto the page."), x, y + 208, 21, T.text, rd::Left, w, true);
            rd::text_wrap(tr_ui("Suéltalos en esa página. NO los copies a la SD: el juego dejaría de abrir. Están en tu PC, en la carpeta romfs.o2n-image original. PC y Switch, en el mismo Wi-Fi.", "Connect your Switch and computer to the same Wi-Fi network. Use the original files from romfs.o2n-image on your computer. Don’t copy them to the SD card. Doing so will prevent Zelda from starting."), x, y + 254, 18, T.sub, w, 26);
            ui::spinner(x + 14, y + 356, 14, T.accent);
            rd::text(tr_ui("Esperando a tu PC…", "Waiting for files…"), x + 44, y + 344, 19, T.sub);
            return true;
        }
        uint64_t t = job->total;
        float p = t ? std::min(1.f, (float)((double)job->done / t)) : 0;
        job->bar = ui::approach(job->bar, p, 10, DT);
        int s = (int)(app::time() - job->t0);
        char pc[16], tm[24];
        snprintf(pc, sizeof(pc), "%d %%", (int)(p * 100));
        snprintf(tm, sizeof(tm), "%d:%02d", s / 60, s % 60);
        const bool last = t && job->done >= t; // ya no hay nada que contar, pero falta guardar
        if (last) snprintf(pc, sizeof(pc), "99 %%");
        rd::text(job->stop ? tr_ui("Pausando…", "Pausing…") : last ? tr_ui("Últimos ajustes…", "Finishing up…") : t ? (job->fixing ? tr_ui("Reparando", "Repairing game files…") : job->character && !job->second ? tr_ui("Agregando", "Adding extras…") : tr_ui("Aligerando el juego", "Optimizing Zelda…")) : tr_ui("Leyendo el juego…", "Reading game files…"), x, y, 30, T.text, rd::Left, 0, true);
        rd::text(last ? tr_ui("Ya casi. Puede tardar un poco: no apagues la consola.", "Almost done. Leave your Switch on.") : tr_ui("No apagues la consola. Mejor si está cargando.", "Keep your Switch plugged in and turned on."), x, y + 48, 19, T.sub);
        rd::rect(x, y + 120, w, 16, 8, T.field);
        if (job->bar > 0.004f) ui::bar(x, y + 116, std::max(24.f, w * job->bar), 24);
        rd::text(pc, x, y + 154, 22, T.text, rd::Left, 0, true);
        rd::text(tm, x + w, y + 154, 22, T.sub, rd::Right);
        return true;
    }
    void character() {
        heading(tr_ui("Adicionales", "Extras"), tr_ui("Extras opcionales para tu juego.", "Choose how Zelda looks and who you play as."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        float x = CX + 40, y = TOP + 36, w = CW - 80;
        if (working(x, y, w)) return;
        const mods::Info& m = g.mods;
        const std::string l = prepare_button();
        const bool light = g.diet == diet::Done || g.diet == diet::Outdated, lost = light && (m.have & 6) != 6;
        std::string a, b;
        if (g.diet == diet::InTitle) { a = tr_ui("Listo", "Ready"); b = tr_ui("Tienes el juego en un solo NSP: ya viene preparado.", "Your NSP already includes the extras. No setup is needed."); }
        else if (g.diet == diet::Halfway) { a = tr_ui("Falta terminar", "Setup incomplete"); b = tr_ui("Se cortó a la mitad. Termínalo antes de abrir el juego.", "Select Finish before you start Zelda."); }
        else if (g.diet == diet::Mixed) { a = tr_ui("Hay archivos revueltos", "Game files need repair"); b = tr_ui("Unos son de antes de comprimir y otros de después: así el juego no abre. Se repara aquí, sin PC.", "Select Repair to fix the mix of original and compressed files on your Switch."); }
        else if (!m.image) { a = tr_ui("Falta el juego", "Game not found"); b = tr_ui("No encuentro romfs.o2n-image en la carpeta del juego.", "GonDog couldn’t find romfs.o2n-image in the game folder."); }
        else if (!m.version) { a = tr_ui("Instala antes la Prueba 130", "Build 130 or later required"); b = tr_ui("Está en Versiones. Después vuelve aquí.", "Install a compatible build under Versions, then return to Extras."); }
        else if (l == tr_ui("Preparar", "Prepare")) { a = tr_ui("Prepara el juego", "Prepare Zelda"); b = tr_ui("Un solo botón lo hace todo. Puede tardar varios minutos.", "GonDog will add extras and compress textures. This may take a few minutes."); }
        else if (only_pc()) { a = gd_en ? "Restore missing extras" : "Faltan " + std::to_string(2 - (m.have >> 1 & 1) - (m.have >> 2 & 1)); b = tr_ui("Se borraron de la SD al comprimir. Se agregan con tu PC, por Wi-Fi.", "Use the original files on your computer to restore these extras over Wi-Fi."); }
        else { a = tr_ui("Listo", "Ready"); b = tr_ui("Dentro de Zelda, pulsa + y − a la vez para elegirlos.", "In Zelda, press + and − together and go to Character to select your extras."); }
        rd::text(a, x, y, 30, a == tr_ui("Listo", "Ready") ? T.accent : T.text, rd::Left, w, true);
        rd::text(b, x, y + 48, 19, T.sub, rd::Left, w);
        const char* names[] = {tr_ui("Jugar con Malon", "Play as Malon"), tr_ui("Link con texturas altas", "High-resolution textures for Link"), tr_ui("Suelo nítido", "Sharper ground textures"), tr_ui("Juego más ligero", "Texture compression")};
        const char* groups[] = {"Mod", tr_ui("Visual", "Graphics"), "", tr_ui("Memoria", "Memory")};
        for (int i = 0; i < 4; i++) {
            bool on = i == 3 ? g.diet == diet::Done || g.diet == diet::InTitle : m.have >> i & 1;
            float ly = y + 116 + i * 44;
            rd::text(groups[i], x, ly, 20, T.sub, rd::Left, 120, true);
            const float ix = x + 130;
            if (on) ui::icon(UG_CHECK, ix + 12, ly + 14, 24, T.accent);
            else rd::circle(ix + 12, ly + 14, 5, (i == 1 || i == 2) && lost ? warn() : T.faint);
            rd::text(names[i], ix + 40, ly, 20, T.text, rd::Left, w - 390);
            rd::text(on ? tr_ui("Listo", "Ready") : (i == 1 || i == 2) && lost ? tr_ui("Falta", "Missing") : "", x + w, ly + 2, 17, !on && (i == 1 || i == 2) && lost ? warn() : T.sub, rd::Right);
        }
        if (l.empty()) return;
        ui::button(CX + 28, BOT - 28 - BH, CW - 56, BH, l, UG_SPARK, true);
        focus.to(CX + 28, BOT - 28 - BH, CW - 56, BH, BH / 2, DT);
        if (in_content) focus.draw();
    }
    void mods_soon() {
        heading("Mods", tr_ui("Más formas de cambiar tu juego.", "Customize your game with community mods."));
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        const float x = CX + 40, y = TOP + 36, w = CW - 80;
        rd::text(tr_ui("Próximamente", "Coming soon"), x, y, 34, T.accent, rd::Left, w, true);
        rd::text_wrap(tr_ui("Aquí podrás poner mods hechos por la comunidad, como otros personajes.", "You’ll be able to install community mods here, including new playable characters."), x, y + 62, 21, T.text, w, 30);
        rd::text_wrap(tr_ui("Mientras tanto, en Adicionales ya puedes jugar con Malon.", "To play as Malon now, go to Extras."), x, y + 128, 19, T.sub, w, 28);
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
                if (p.who.commits) rd::text(std::to_string(p.who.commits) + tr_ui(" cambios", p.who.commits == 1 ? " commit" : " commits"), CX + W - 32, y + 12, 17, T.sub, rd::Right);
                y += 60;
            }
            y += 10;
        }
        if (rest) rd::text(tr_ui("y ", "and ") + std::to_string(rest) + tr_ui(" más", " more"), CX + 96, y - 4, 17, T.sub);
    }
    void draw(float) override {
        sidebar();
        if (sec == Character) character();
        else if (sec == Mods) mods_soon();
        else if (sec == Reports) reports();
        else if (sec == Github) github();
        else if (sec == UpdateApp) {
            heading(tr_ui("Actualizar app", "Update app"), tr_ui("La actualización oficial podría quitar el selector de idioma.", "The official update may remove the language selector."));
        } else versions();
    }
};
} // namespace

Screen* make_home_screen() { return new Home; }
