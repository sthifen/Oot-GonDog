#include "language.hpp"
// GonDog: barra lateral a la izquierda y, a la derecha, la sección elegida.
#include <algorithm>
#include <map>
#include <mutex>
#include <thread>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"

#include <unistd.h>

#include "app.hpp"
#include "catalog.hpp"
#include "core.hpp"
#include "cover.hpp"
#include "icons.hpp"
#include "lan.hpp"
#include "logo.inc"
#include "net.hpp"
#include "rapidos.hpp"
#include "report.hpp"
#include "qrcodegen.h"
#include "cable.hpp"
#ifdef GD_PC
#include "../pc/pantalla.hpp"
#include "../pc/pc.hpp"
#endif

using ui::T;

namespace {
#ifdef GD_PC
#define EN_PC(pc, consola) (pc)
#else
#define EN_PC(pc, consola) (consola)
#endif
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
    if (!m.st.title_data || EN_PC(false, m.st.only_title && m.st.behind)) m.files = files::check(m.st.folder); // un NSP único que no se deja leer: lo que hace falta para pasarlo a carpetas
    m.diet = m.st.title_data ? diet::InTitle : diet::check(m.st.folder);
    core::trace("revisar personaje");
    m.mods = {};
    if (m.st.title_data) { m.mods.have = title::has_data(2) ? 7 : 0; m.mods.keys = true; }
    else m.mods = mods::check(m.st.folder, m.diet);
    if (m.st.behind) m.mods.shaders = false; // manda el programa: game.ini pudo copiarse a mano o quedar de otra versión
    core::trace("revisar shaders");
    if (m.st.title_data) m.fast.state = rapidos::Done;
    else {
        if (m.st.installed) rapidos::fit(m.st.folder, m.mods.shaders);
        if (m.st.installed && m.mods.version && !files::left(m.files)) rapidos::lists(m.st.folder);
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

// ───────── Fotos de los mods: de su página, y guardadas en la SD para la próxima ─────────
struct Photos {
    struct P { core::Bytes img; rd::Tex tex; bool bad = false; };
    std::map<int, P> list; // por página
    std::mutex mu;
    std::thread th;
    std::atomic<bool> stop{false}, busy{false};
    std::atomic<float> again{0}; // sin red: cuándo volver a probar
    // Una a la vez: primero la que se está viendo, y luego las demás de la lista.
    void want(int first) {
        if (busy) return;
        if (th.joinable()) th.join();
        if (app::time() < again) return;
        const Offer* o = nullptr;
        {
            std::lock_guard<std::mutex> lk(mu);
            for (auto& k : kOffers) if (!list.count(k.page) && (!o || k.page == first)) o = &k;
        }
        if (!o) return;
        busy = true;
        th = std::thread([this, o] {
            const std::string dir = std::string(core::kData) + "/fotos", file = dir + "/" + o->pic;
            P p;
            bool net = true;
            if (!core::read_file(file, p.img) || p.img.empty()) {
                HttpResult r = http_get(std::string("https://images.gamebanana.com/img/ss/mods/") + o->pic, &stop, 90);
                net = r.ok || r.status >= 400;
                p.bad = !r.ok || !cover::shrink(r.body, 760, p.img);
                if (!p.bad && core::make_dirs(dir)) core::write_file(file, p.img);
            }
            if (net) {
                std::lock_guard<std::mutex> lk(mu);
                list[o->page] = std::move(p);
            } else again = app::time() + 20;
            busy = false;
        });
    }
    const rd::Tex* get(int page, bool& waiting) {
        std::lock_guard<std::mutex> lk(mu);
        auto it = list.find(page);
        waiting = it == list.end() && app::time() >= again;
        if (it == list.end() || it->second.bad) return nullptr;
        P& p = it->second;
        if (!p.img.empty()) {
            p.tex = decode(p.img.data(), p.img.size());
            p.bad = !p.tex;
            core::Bytes().swap(p.img);
        }
        return p.bad ? nullptr : &p.tex;
    }
    ~Photos() {
        stop = true;
        if (th.joinable()) th.join();
        for (auto& [k, p] : list) rd::destroy(p.tex);
    }
};

// ───────── Trabajo en marcha: todo lo que falte, en orden ─────────
static const char* trees_name();
struct Work {
    enum Step { Fix, Make, Squeeze, Keys, Shade, Rest }; // comprimir borra las texturas de las que salen los adicionales: va después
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
    std::shared_ptr<diet::Opened> orig; // lo mismo, de una carpeta de esta PC
    Work(std::vector<Step> s, bool from_pc = false, std::shared_ptr<diet::Opened> o = nullptr) : steps(std::move(s)), orig(std::move(o)) {
#ifdef GD_PC
        gdpc::ocupado++;
#endif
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
                core::trace(steps[i] == Fix ? "paso: reparar" : steps[i] == Make ? "paso: adicionales" : steps[i] == Squeeze ? "paso: aligerar" : steps[i] == Keys ? "paso: memoria" : "paso: shaders");
                if (steps[i] == Fix) {
                    diet::Result r = diet::repair(f, done, total, stop);
                    core::trace(("reparar: " + std::to_string(r.rc) + ", " + std::to_string(r.cut) + " " + r.err).c_str());
                    if (r.rc < 0) err = r.err;
                    fixed = r.rc == 0;
                    d = diet::check(f);
                } else if (steps[i] == Make) {
                    total = rapidos::packed(f);
                    if (!rapidos::unpack(f, done, stop)) { err = tr_ui("No se pudo escribir en la SD. Revisa el espacio.", "Could not write to the SD card. Check the free space."); break; }
                    done = total = 0;
                    mods::Result r = mods::run(f, d, done, total, stop, orig ? orig : std::shared_ptr<diet::Opened>(pc));
                    err = r.err;
                    if (pc) pc->finish(r.rc == 0 && err.empty() ? tr_ui("Listo. Ya puedes cerrar esta página.", "Done. You can close this page.") : r.rc == 1 ? tr_ui("Se detuvo en la Switch.", "Stopped on the Switch.") : err);
                    if (err.empty() && !stop) {
                        const mods::Info m = mods::check(f, d);
                        std::string dir;
#ifdef GD_PC
                        if (m.trees && !m.trees_here) dir = gdpc::busca_arboles(stop);
#endif
                        if (m.trees_here || !dir.empty()) mods::add_trees(f, trees_name(), stop, dir); // ya los tiene: se ponen y ya
                    }
                } else if (steps[i] == Squeeze) {
                    diet::Result r = diet::run(f, done, total, stop);
                    if (r.rc < 0) err = r.err;
                    // La compresión cambia la tabla de tamaños: los adicionales se ajustan a la nueva.
                    if (r.rc == 0) {
                        core::trace("ajustar adicionales");
                        std::string e = mods::reseal(f);
                        if (!e.empty()) core::trace(("ajustar adicionales: " + e).c_str());
                    }
                } else if (steps[i] == Keys) {
                    err = mods::key_shaders(f, done, total, stop);
                } else {
                    rapidos::Result r = rapidos::run(f, done, total, stop, steps[i] == Rest);
                    if (r.rc < 0) err = r.err;
                    skipped = r.rc == 0 ? std::max(skipped, r.skipped) : 0; // el segundo vuelve a intentar los del primero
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
#ifdef GD_PC
        cable::paciencia(false);
#endif
        if (th.joinable()) th.join();
#ifdef GD_PC
        gdpc::ocupado--;
#endif
    }
};

static const char* trees_name() { return gd_en ? kTreesOffer.en : kTreesOffer.es; }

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
    float box_t = 0, box_at = 0; // box_at: cuándo llegó lo último
    uint64_t box_got = 0;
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
    // Mods
    std::vector<mods::Extra> own;
    struct Row { int own; const Offer* get; float y; }; // uno que ya tiene, uno del catálogo, o ninguno: agregar
    std::vector<Row> rows{{-1, nullptr, 0}};
    float heads[2] = {-1, -1}; // los títulos de la lista: Link y Extras
    Photos photos;
    int mod_at = 0;
    float mod_scroll = 0, mod_drag = 0;
    bool own_ready = false;
    // Lo que se está recibiendo de un celular o una PC
    std::shared_ptr<lan::Mail> post;
    lan::Kind post_kind = lan::Photo;
    std::string post_url;
    rd::Tex link_qr; // el de la página abierta ahora
    std::string link_of;

    ~Home() override {
        close_post();
        rd::destroy(link_qr);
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
                const char* url = core::kReleases;
#ifndef __SWITCH__
                if (const char* e = getenv("GONDOG_RELEASES")) url = e;
#endif
                core::trace("preguntar a GitHub");
                HttpResult r;
                std::thread ask([&] { r = http_get(url, &cancel, 30); }); // mientras responde, se lee esta app
                core::Bytes b;
                if (!app::self_path().empty() && core::read_file(app::self_path(), b)) m->self_sha = core::sha_hex(b.data(), b.size());
                ask.join();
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
                take(*m);
                select_best();
                if (!g.st.pending.empty())
                    app::dialog(tr_ui("Un cambio quedó a medias", "Version change interrupted"), tr_ui("Puedo dejar el juego como estaba antes.", "Restore the previous version of Zelda?"), {tr_ui("Luego", "Later"), tr_ui("Restaurar", "Restore")},
                                [this](int b) { if (b == 1) restore(g.st.pending, tr_ui("Todo quedó como antes", "Previous version restored")); });
                else if (g.diet == diet::Halfway)
                    app::dialog(tr_ui("Se cortó a la mitad", "Setup interrupted"), tr_ui("No abras el juego todavía: hay que terminarla.", "Finish preparing Zelda before you start the game."), {tr_ui("Luego", "Later"), tr_ui("Terminar", "Finish")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (g.st.new_packs) warn_packs(nullptr);
                else if (new_app())
                    app::dialog(tr_ui("Hay una versión nueva de GonDog", "A new version of GonDog is available"), EN_PC(tr_ui("Se abre la página para descargarla. Cámbiala por la que tienes.", "The download page will open. Replace the one you have."), tr_ui("Se descarga, se cierra y se vuelve a abrir sola.", "It downloads, closes and opens again by itself.")),
                                {tr_ui("Luego", "Later"), tr_ui("Actualizar", "Update")}, [this](int b) { if (b == 1) update_app(); });
                // Sin red o con una app vieja no se puede saber si es otra: no se dice nada.
                else if (!g.st.was.empty() && (g.st.label != core::kUnknown || g.net_err.empty())) changed_outside();
                else if (g.diet == diet::Mixed && g.mods.version)
                    app::dialog(tr_ui("El juego no va a abrir así", "Zelda won’t start"), tr_ui("Hay archivos de antes y de después de comprimir revueltos, y así el juego no abre. Se arregla aquí, sin PC.", "Files from before and after compression are mixed, so the game won’t start. GonDog can fix it here, without a computer."), {tr_ui("Luego", "Later"), tr_ui("Reparar", "Repair")},
                                [this](int b) { if (b == 1) prepare(); });
                else if (missing()) { sec = Character; in_content = true; } // el dibujo dice cuáles y dónde
                else if (todo() && (!must_update() || g.st.from_title)) // la 202 de carpetas encima de un NSP único se llama igual y no abre
                    app::dialog(tr_ui("Falta preparar el juego", "The game isn’t ready yet"), tr_ui("Un botón hace todo lo que falta. Tus partidas no se tocan.", "One button does everything that’s left. Your saves stay untouched."),
                                {tr_ui("Luego", "Later"), tr_ui("Preparar todo", "Set up everything")}, [this](int b) { if (b == 1) prepare(); });
                else if (core::fan_tool())
                    app::dialog(tr_ui("Tienes NX-FanControl encendido", "NX-FanControl is turned on"), tr_ui("A alguien le cerraba Zelda al abrirlo, y apagándolo le abrió. Si te pasa, apágalo en su menú y reinicia la consola.", "It made Zelda close at startup for one player, and turning it off fixed it. If that happens to you, turn it off in its menu and restart the console."),
                                {tr_ui("Entendido", "OK")}, [](int) {});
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
        if (!top || !g.st.installed || g.st.tag.empty() || !core::newer(top->tag, g.st.tag)) return;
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
#ifdef GD_PC
                app::set_cancelable(true);
                if (*ok && !cable::pasa([](const std::string& s) { app::set_busy_msg(s); }, cancel, *err)) {
                    *ok = false;
                    if (err->empty()) *err = tr_ui("Quedó guardado en esta PC y falta pasarlo a la Switch. No abras Zelda hasta terminar de pasarlo.", "It’s saved on this computer but not on your Switch yet. Don’t open Zelda until it’s copied.");
                } // «instalada» se dice cuando ya está en la Switch
#endif
                app::set_cancelable(false);
                cover::keep();
                load_local(*m);
            },
            [=, this] {
                take(*m);
                ver = std::clamp(ver, 0, std::max(0, (int)g.ver.size() - 1));
                for (size_t i = 0; i < g.ver.size(); i++)
                    if (*ok && g.ver[i].installed) ver = i;
                if (!*ok) {
                    if (*err == tr_ui("Cancelado.", "Canceled.")) app::toast(*err);
                    else app::dialog(tr_ui("No se pudo", "Something went wrong"), *err);
                } else if (go_on) prepare(true);
                else if (todo() && !must_update()) { // quien vuelve a una vieja lo hizo a propósito
                    app::dialog(msg, tr_ui("Falta prepararlo: un botón hace todo lo que falta.", "It still needs setup: one button does everything that’s left."), {tr_ui("Ahora no", "Not now"), tr_ui("Preparar todo", "Set up everything")},
                                [this](int b) { if (b == 1) prepare(); });
                }
#ifdef GD_PC
                else if (gdpc::por_instalar()) app::dialog(tr_ui("Falta un paso en la Switch", "One step left on your Switch"), gdpc::como_instalar());
#endif
                else app::toast(msg);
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
        if (g.st.only_title || (g.st.from_title && !(v.published && v.rel.one))) {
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
    void prepare(bool going = false) { // going: viene de instalar, ya dijo que sí
        sec = Character;
        in_content = true;
        if (missing()) { open_box(); return; }
        if (must_install() || must_update()) {
            const core::Release* r = core::newest(g.rel);
            if (!r) { app::dialog(must_update() ? tr_ui("Primero hay que actualizar", "Update the port first") : tr_ui("Falta instalar la versión", "The port isn’t installed yet"), tr_ui("Conecta la Switch a internet, cierra GonDog y ábrelo otra vez.", "Connect your Switch to the internet, then close GonDog and open it again.")); return; }
            app::dialog(tr_ui("Preparar el juego", "Set up the game"), tr_ui("Instala la ", "Installs ") + gd_label(r->name) + tr_ui(" y luego sigue con lo demás. Tus partidas no se tocan.", " and then does the rest. Your saves stay untouched."), {tr_ui("Ahora no", "Not now"), tr_ui("Empezar", "Start")}, [this, r = *r](int b) {
                if (b == 1) change("", [r](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); }, true);
            });
            return;
        }
        if (!todo() && no_trees()) { ask_trees(); return; }
        std::vector<Work::Step> v;
        const bool mixed = g.diet == diet::Mixed;
        if (mixed) v.push_back(Work::Fix);
        if (mixed || must_make()) v.push_back(Work::Make);
        if (must_squeeze()) v.push_back(Work::Squeeze);
        if (must_key()) v.push_back(Work::Keys);
        if (must_shade()) v.push_back(Work::Shade);
        const bool pc = v.empty() && only_pc();
        if (pc) v.push_back(Work::Make);
        if (v.empty()) return;
#ifdef GD_PC
        if (pc) { from_folder(v); return; }
#endif
        auto go = [=, this] { job = std::make_unique<Work>(v, pc); };
        std::string t;
        if (must_squeeze() && g.diet == diet::Ready) t = tr_ui("Guarda antes en tu PC una copia de romfs.o2n-image: aligerar el juego no se deshace desde aquí.", "First, keep a copy of romfs.o2n-image on your computer: making the game lighter can’t be undone from here.");
        if (must_shade() && g.fast.need > 300) t += std::string(t.empty() ? "" : " ") + (g.fast.need < 4000 ? tr_ui("Tus shaders sirven. Solo se rehacen los que hacían temblar hojas y lianas: unos 10 minutos.", "Your shaders work. Only the ones that made leaves and vines shake are made again: about 10 minutes.") : !g.fast.rest ? tr_ui("Sin shaders.pack hay que hacer todos los shaders, y son unas tres horas. Puedes pausar y seguir otro día.", "Without shaders.pack every shader has to be made, and that takes about three hours. You can pause and continue another day.") : tr_ui("Los shaders que más se usan tardan una media hora, y con ellos ya puedes jugar.", "The most used shaders take about half an hour, and then you can play."));
#ifdef GD_PC
        t = !must_shade() || g.fast.need <= 500 ? "" : cable::modo() != cable::Switch ? tr_ui("Lo hace esta PC con todos sus núcleos, en la misma tarjeta. ", "This computer does it with all its cores, right on the card. ") : tr_ui("Lo hace esta PC con todos sus núcleos y luego lo pasa a la Switch. ", "This computer does it with all its cores and then copies it to your Switch. ");
        if (must_squeeze() && cable::modo() == cable::Switch) {
            uint64_t hacen = 0, hay = 0;
            if (!cable::cabe_aqui(hacen, hay)) {
                char m[400];
                snprintf(m, sizeof(m), tr_ui("El juego se aligera en esta PC y hacen falta %d GB libres en su disco; quedan %d. Libera espacio, o mete la tarjeta SD en la PC y elígela al abrir GonDog: ahí no hace falta.", "The game is made lighter on this computer, which needs %d GB free on its disk; there are %d. Free up some space, or put the SD card in the computer and choose it when GonDog opens: that way needs none."), (int)(hacen / 1000000000) + 1, (int)(hay / 1000000000));
                app::dialog(tr_ui("Falta espacio en la PC", "Not enough space on this computer"), m);
                return;
            }
        }
        if (must_squeeze() && g.diet == diet::Ready && cable::modo() == cable::Switch && cable::originales().empty()) {
            app::dialog(tr_ui("Preparar el juego", "Set up the game"), t + tr_ui("Para aligerarlo hay que leer casi todo el juego. Si tienes en esta PC la carpeta romfs.o2n-image original, elígela: es más rápido que por el cable. Aligerarlo no se deshace: guarda esa carpeta.", "Making it lighter means reading almost the whole game. If the original romfs.o2n-image folder is on this computer, choose it: it’s faster than the cable. It can’t be undone, so keep that folder."),
                        {tr_ui("Ahora no", "Not now"), tr_ui("Por el cable", "Use the cable"), tr_ui("Elegir carpeta", "Choose folder")}, [this, go](int b) {
                if (b == 1) go();
                if (b != 2) return;
                const std::string d = gdpc::elige_carpeta(tr_ui("Elige la carpeta romfs.o2n-image original", "Choose the original romfs.o2n-image folder"));
                if (d.empty() || d == "?") return;
                auto e = std::make_shared<std::string>();
                auto ok = std::make_shared<bool>(false);
                app::run_busy(tr_ui("Comparando con la consola…", "Comparing with the console…"), [=](const std::atomic<bool>&) { *ok = cable::originales(d, *e); }, [=] {
                    if (*ok) go();
                    else app::dialog(tr_ui("No sirve esa carpeta", "That folder won’t work"), *e);
                });
            });
            return;
        }
        if (must_squeeze() && g.diet == diet::Ready) t += tr_ui("Guarda antes una copia de romfs.o2n-image: aligerar el juego no se deshace desde aquí.", "First, keep a copy of romfs.o2n-image: making the game lighter can’t be undone from here.");
#endif
        if (t.empty() || (going && !must_squeeze())) go();
        else app::dialog(tr_ui("Preparar el juego", "Set up the game"), t, {tr_ui("Ahora no", "Not now"), tr_ui("Empezar", "Start")}, [go](int b) { if (b == 1) go(); });
    }
#ifdef GD_PC
    // Las texturas altas y el suelo, de la carpeta original que está en esta PC.
    void from_folder(const std::vector<Work::Step>& v) {
        const std::string d = gdpc::elige_carpeta(tr_ui("Elige la carpeta romfs.o2n-image original", "Choose the original romfs.o2n-image folder"));
        if (d.empty() || d == "?") return;
        std::string e, p;
        if (!gdpc::misma_imagen(g.st.folder, d, p, e)) { app::dialog(tr_ui("No sirve esa carpeta", "That folder won’t work"), e); return; }
        job = std::make_unique<Work>(v, false, diet::open_parts(p));
    }
    void game_folder(const std::string& d) {
        if (d.empty()) return;
        if (d == "?") { app::dialog(tr_ui("Arrástrala aquí", "Drag it here"), tr_ui("No encontré con qué abrir carpetas. Arrastra la carpeta del juego a esta ventana.", "No file picker was found. Drag the game folder onto this window.")); return; }
        auto e = std::make_shared<std::string>();
        auto m = std::make_shared<Model>(g);
        gdpc::ocupado++;
        app::run_busy(tr_ui("Buscando los archivos…", "Looking for the files…"), [=](const std::atomic<bool>& c) {
            app::set_cancelable(true);
            *e = gdpc::mete_juego(g.st.folder, d, c);
            app::set_cancelable(false);
            load_local(*m);
        }, [=, this] {
            gdpc::ocupado--;
            take(*m);
            if (!e->empty()) app::dialog(tr_ui("No se pudo", "Something went wrong"), *e);
            else if (!missing()) prepare();
        });
    }
    void take_mod(const std::string& file) {
        if (file.empty()) return;
        if (file == "?") { app::dialog(tr_ui("Arrástralo aquí", "Drag it here"), tr_ui("No encontré con qué abrir archivos. Arrastra el mod a esta ventana.", "No file picker was found. Drag the mod onto this window.")); return; }
        auto r = std::make_shared<mods::Added>();
        auto n = std::make_shared<std::atomic<uint64_t>>(0);
        const std::string f = g.st.folder;
        std::string name = file.substr(file.rfind('/') + 1);
        name = name.substr(0, name.rfind('.'));
        gdpc::ocupado++;
        app::run_busy(tr_ui("Preparando el mod…", "Preparing the mod…"), [=](const std::atomic<bool>& c) { app::set_cancelable(true); *r = mods::add(f, file, name, *n, c); }, [=, this] { gdpc::ocupado--; mod_added(*r); });
    }
    void take_trees(const std::string& d) {
        if (d.empty() || d == "?") return;
        auto r = std::make_shared<mods::Added>();
        auto n = std::make_shared<std::atomic<uint64_t>>(0);
        const std::string f = g.st.folder;
        gdpc::ocupado++;
        app::run_busy(tr_ui("Poniendo los árboles…", "Adding the trees…"), [=](const std::atomic<bool>& c) {
            std::string zip;
            r->err = gdpc::junta_arboles(d, zip);
            if (r->err.empty()) *r = mods::add(f, zip, gd_en ? kTreesOffer.en : kTreesOffer.es, *n, c, mods::Kind::Extra, mods::kTreesPage);
            unlink(zip.c_str());
        }, [=, this] { gdpc::ocupado--; mod_added(*r); });
    }
    // Lo que se arrastró a la ventana: una carpeta es el juego o los árboles; un archivo, un mod.
    void dropped(const std::string& p) {
        if (missing()) { sec = Character; in_content = true; game_folder(p); return; }
        if (sec != Mods || !in_content || (offer() && offer()->file)) { sec = Mods; in_content = true; mod_at = 0; }
        if (!g.st.installed || !g.mods.version || g.diet == diet::Halfway || g.diet == diet::Mixed) { app::toast(tr_ui("Primero termina de preparar el juego", "Finish setting up the game first")); return; }
        if (offer() && !offer()->file) take_trees(p);
        else take_mod(p);
    }
#endif
    // Los que no hacen falta para jugar: uno a uno son pocos segundos, pero son muchos.
    void rest_shaders() {
        if (g.fast.low) { app::dialog(tr_ui("Los demás shaders", "The remaining shaders"), memory_note()); return; }
        app::dialog(tr_ui("Los demás shaders", "The remaining shaders"), tr_ui("Ya puedes jugar: esto es opcional. Mejora ", "You can play already: this is optional. It improves ") + std::to_string(g.fast.rest) + EN_PC(tr_ui(" shaders que se usan menos. Los hace esta PC y luego los pasa a la Switch. Pausa cuando quieras: lo hecho ya cuenta.", " less used shaders. This computer makes them and then copies them to your Switch. Pause whenever you like: whatever is done already counts."), tr_ui(" shaders que se usan menos, los más usados primero. Pausa cuando quieras: lo hecho ya cuenta.", " less used shaders, the most used first. Pause whenever you like: whatever is done already counts.")),
                    {tr_ui("Ahora no", "Not now"), tr_ui("Empezar", "Start")}, [this](int b) { if (b == 1) job = std::make_unique<Work>(std::vector<Work::Step>{Work::Rest}); });
    }
    void open_box() {
#ifdef GD_PC
        game_folder(gdpc::elige_carpeta(tr_ui("Elige la carpeta de tu juego", "Choose your game folder")));
        return;
#endif
        std::string e;
        box_has = g.files;
        box = lan::receive(g.st.folder, box_url, e);
        if (!box) { app::dialog(tr_ui("No se pudo", "Something went wrong"), e); return; }
        box_got = 0;
        box_at = app::time();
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
                      [=, this] { take(*m); if (go_on) prepare(); });
    }
    void swap_shaders() {
        const bool mine = g.fast.own && g.fast.state == rapidos::Done;
        app::dialog(mine ? tr_ui("Volver a tus shaders", "Restore your shaders") : tr_ui("Cambiar tus shaders", "Replace your shaders"), mine ? tr_ui("Se BORRAN los de GonDog y quedan los que tenías antes. Volver a hacerlos tarda.", "GonDog’s shaders are DELETED and your previous ones come back. Making them again takes a while.") : tr_ui("Hace los de GonDog. Los tuyos se guardan y puedes volver a ellos.", "Makes GonDog’s shaders. Yours are saved and you can go back to them."),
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
#ifdef GD_PC
        gdpc::abre_web(std::string(core::kRepo) + "/releases");
        return;
#endif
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
        return v.best && !g.st.tag.empty() && core::newer(v.rel.tag, g.st.tag) ? tr_ui("Actualizar", "Update") : tr_ui("Instalar", "Install");
    }
    // Un solo botón para todo, y siempre en el mismo orden: comprimir borra las texturas de las que sale lo demás.
    static bool must_make() {
        const mods::Info& m = g.mods;
        return m.image && m.version && (g.fast.inside || m.trees_here || !(m.have & mods::Malon) || ((m.originals || m.inside) && (m.have & 6) != 6) || !m.fresh || !m.listed);
    }
    static bool must_squeeze() { return g.diet == diet::Halfway || (g.mods.version && (g.diet == diet::Ready || g.diet == diet::Outdated || g.diet == diet::Mixed)); }
    static bool only_pc() {
        return !must_make() && !must_squeeze() && g.mods.image && g.mods.version && (g.diet == diet::Done) && (g.mods.have & 6) != 6;
    }
    // La preparación en la PC dejó los pinos y setos de cerca en un triángulo: no se ven. Solo los tiene la copia de cada quien.
    static bool no_trees() { return g.mods.trees && g.mods.version && !g.st.title_data && g.diet != diet::Halfway && g.diet != diet::Mixed && !must_update(); }
    void ask_trees() {
#ifdef GD_PC
        auto r = std::make_shared<mods::Added>();
        const std::string f = g.st.folder;
        gdpc::ocupado++;
        app::run_busy(tr_ui("Buscando los árboles en esta PC…", "Looking for the trees on this computer…"), [=](const std::atomic<bool>& c) {
            app::set_cancelable(true);
            const std::string d = gdpc::busca_arboles(c);
            if (d.empty()) r->err = "-";
            else *r = mods::add_trees(f, trees_name(), c, d);
        }, [=, this] { gdpc::ocupado--; if (r->err.empty()) mod_added(*r); else tell_trees(); });
#else
        tell_trees();
#endif
    }
    void tell_trees() {
        app::dialog(tr_ui("Árboles de cerca (opcional)", "Nearby trees (optional)"), tr_ui("Ya puedes jugar sin esto. Son 38 modelos de pinos y setos que de cerca no se ven: se recortaron al preparar el juego en la PC. GonDog los buscó y no los encontró.\n\nEstán en la carpeta romfs original de tu juego, dentro de Model, con nombres como Land_HrlField_Tree_A_01.bfres.zs. Son 1,3 MB: GonDog los toma de ahí.", "You can play without this. These are 38 pine and hedge models you can’t see up close: they were trimmed when the game was prepared on a computer. GonDog looked for them and didn’t find them.\n\nThey are in your game’s original romfs folder, inside Model, with names like Land_HrlField_Tree_A_01.bfres.zs. They take 1.3 MB: GonDog takes them from there."),
                    {tr_ui("Ahora no", "Not now"), tr_ui("Tengo esa carpeta", "I have that folder")}, [this](int b) { if (b == 1) open_post(lan::Trees); });
    }
    static bool must_install() { // sin el ícono en HOME también falta, aunque la carpeta esté al día
        return !g.st.label.empty() && (!g.st.installed || (!g.st.title_data && !g.mods.version));
    }
    // Con una versión anterior se puede jugar, pero los shaders de ahora no son para ella: «Preparar todo» primero actualiza.
    static bool must_update() { return !must_install() && g.st.installed && !g.st.title_data && !g.st.label.empty() && !g.mods.shaders; }
    static bool must_key() { return g.mods.version && !g.mods.keys && g.diet != diet::Unknown && g.diet != diet::NoImage; }
    static bool must_shade() { return (g.fast.state == rapidos::Ready || g.fast.state == rapidos::Halfway); }
    static bool has_rest() { return !missing() && !must_update() && !g.st.title_data && g.fast.rest && g.fast.state == rapidos::Done; }
    static bool missing() { return files::left(g.files) != 0; }
    static bool todo() { return must_install() || must_make() || must_squeeze() || must_key() || must_shade(); }
    static void take(const Model& m) { // y se anota lo que GonDog cree que falta: con eso se entiende un reporte
        g = m;
        std::string t = "estado: " + (g.st.label.empty() ? "sin instalar" : g.st.label) + (g.st.only_title ? " (NSP solo)" : g.st.title_data ? " (NSP)" : g.st.from_title ? " (datos del NSP)" : "") + " | falta:";
        for (auto& p : g.files) if (p.state == files::Bad || (p.state == files::Missing && !p.extra)) t += " " + p.name();
        if (must_install()) t += " instalar";
        if (must_update()) t += " actualizar";
        if (must_make()) t += " adicionales";
        if (must_squeeze()) t += " aligerar";
        if (must_key()) t += " memoria";
        if (must_shade()) t += " shaders=" + std::to_string(g.fast.need);
        if (no_trees()) t += " arboles";
        core::trace((t + " | shaders opcionales " + std::to_string(g.fast.rest)).c_str());
    }
    static bool can_swap() { return !missing() && !must_update() && !g.st.title_data && (g.fast.state == rapidos::Other || (g.fast.own && g.fast.state == rapidos::Done)); }
#ifdef GD_PC
    static const char* kSend() { return tr_ui("Elegir la carpeta del juego", "Choose the game folder"); }
#else
    static const char* kSend() { return tr_ui("Enviarlos desde la PC", "Send from computer"); }
#endif
    static std::string prepare_button() {
        return missing() ? kSend() : g.diet == diet::Halfway ? tr_ui("Terminar", "Finish") : g.diet == diet::Mixed && must_squeeze() ? tr_ui("Reparar", "Repair") : todo() || must_update() ? tr_ui("Preparar todo", "Set up everything") : no_trees() ? tr_ui("Árboles de cerca (opcional)", "Nearby trees (optional)") : only_pc() ? tr_ui("Agregar lo que falta", "Add what’s missing") : "";
    }
    void press() {
        bool p;
        if (sec == Versions) {
            if (g.ver.empty()) refresh();
            else if (!version_button(p).empty()) install(g.ver[ver]);
        } else if (sec == Character && !job && !prepare_button().empty()) prepare();
        else if (sec == Cover) cover_press();
        else if (sec == Mods) mods_press();
        else if (sec == Reports) report_press();
        else if (sec == UpdateApp) update_app();
    }

    // ── Recibir algo de un celular o una PC ──
    void open_post(lan::Kind k) {
#ifdef GD_PC
        if (k == lan::Trees) take_trees(gdpc::elige_carpeta(tr_ui("Elige la carpeta romfs de tu copia, la de antes de prepararla", "Choose the romfs folder from your copy, before you prepared it")));
        else take_mod(gdpc::elige_archivo(tr_ui("Elige el mod: .zip, .rar o .7z", "Choose the mod: .zip, .rar or .7z")));
        return;
#endif
        std::string e;
        post = lan::mail(k, post_url, e);
        if (!post) { app::dialog(tr_ui("No se pudo", "Something went wrong"), e); return; }
        post_kind = k;
        title::begin_work(); // que la consola no se duerma
    }
    void close_post() {
        if (!post) return;
        post.reset();
        title::end_work();
    }
    void post_arrived() {
        const std::string file = post->file(), name = post->name();
        std::this_thread::sleep_for(std::chrono::milliseconds(300)); // que la página alcance a leerlo
        close_post();
        if (post_kind == lan::Photo) {
            load_arts("mia:" + file);
            return;
        }
        auto r = std::make_shared<mods::Added>();
        auto n = std::make_shared<std::atomic<uint64_t>>(0);
        const std::string f = g.st.folder;
        const bool trees = post_kind == lan::Trees;
        app::run_busy(trees ? tr_ui("Poniendo los árboles…", "Adding the trees…") : tr_ui("Preparando el mod…", "Preparing the mod…"), [=](const std::atomic<bool>& c) {
            app::set_cancelable(true);
            *r = trees ? mods::add(f, file, gd_en ? kTreesOffer.en : kTreesOffer.es, *n, c, mods::Kind::Extra, mods::kTreesPage) : mods::add(f, file, name, *n, c);
            unlink(file.c_str());
        }, [=, this] { mod_added(*r); });
    }
    void mod_added(const mods::Added& r) {
        load_own();
        if (!r.err.empty()) { app::dialog(tr_ui("No se pudo", "Something went wrong"), r.err); return; }
        for (size_t i = 0; i < rows.size(); i++) if (rows[i].own >= 0 && own[rows[i].own].id == r.id) mod_at = i;
        const bool trees = rows[mod_at].own >= 0 && own[rows[mod_at].own].page == mods::kTreesPage;
        std::string t = trees ? tr_ui("Abre Zelda: los pinos y setos de cerca ya se ven.", "Open Zelda: nearby pines and hedges are back.") : r.extra ? tr_ui("Ya está puesto: abre Zelda para verlo. Aquí mismo lo apagas cuando quieras.", "It’s on: open Zelda to see it. You can turn it off right here.")
                                : tr_ui("Ya está puesto: abre Zelda para verlo. Para volver al de antes, elígelo aquí mismo.", "It’s on: open Zelda to see it. To go back, choose the previous one right here.");
        if (r.left) t += tr_ui(" Traía también ", " It also had ") + std::to_string(r.left) + (r.left == 1 ? tr_ui(" archivo que aquí no se usa: puede verse incompleto.", " file that is not used here, so it may look incomplete.") : tr_ui(" archivos que aquí no se usan: puede verse incompleto.", " files that are not used here, so it may look incomplete."));
#ifdef GD_PC
        gdpc::al_pasar([t, trees] { app::dialog(trees ? tr_ui("Árboles puestos", "Trees added") : tr_ui("Mod agregado", "Mod added"), t); });
#else
        app::dialog(trees ? tr_ui("Árboles puestos", "Trees added") : tr_ui("Mod agregado", "Mod added"), t);
#endif
    }
    // ¿Ya lo tiene? Por su número de página, o por el nombre si lo agregó a mano.
    static bool has(const std::vector<mods::Extra>& v, const Offer& o) {
        return std::any_of(v.begin(), v.end(), [&](const mods::Extra& x) { return x.page == o.page || (!x.page && (x.name == o.es || x.name == o.en)); });
    }
    int last_mod() const { return (int)rows.size() - 1; }
    const mods::Extra* own_mod() const { return rows[mod_at].own >= 0 ? &own[rows[mod_at].own] : nullptr; }
    const Offer* offer() const { return rows[mod_at].get; }
    // El del catálogo que corresponde a lo elegido: de ahí salen su autor y su foto.
    const Offer* known() const {
        if (const mods::Extra* m = own_mod()) {
            if (m->page == mods::kTreesPage) return &kTreesOffer;
            for (auto& k : kOffers) if (has({*m}, k)) return &k;
        }
        return offer();
    }
    static std::string mega(uint64_t n) {
        char b[24];
        snprintf(b, sizeof(b), n < 100000 ? "%.2f MB" : "%.1f MB", n / 1e6);
        if (!gd_en) std::replace(b, b + strlen(b), '.', ',');
        return b;
    }
    void get_offer(const Offer& o) {
        const std::string name = gd_en ? o.en : o.es;
        app::dialog(name, std::string(gd_en ? o.what_en : o.what_es) + tr_ui(" Es de ", " By ") + o.by + tr_ui(": se descarga de su página en GameBanana (", ", downloaded from its GameBanana page (") + mega(o.size) + tr_ui(") y se agrega solo.", ") and added for you."), {tr_ui("Cancelar", "Cancel"), tr_ui("Descargar", "Download")}, [this, o, name](int b) {
            if (b != 1) return;
            if (title::running() == title::Game) { app::dialog(tr_ui("No se pudo", "Something went wrong"), tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first.")); return; }
            auto r = std::make_shared<mods::Added>();
            auto n = std::make_shared<std::atomic<uint64_t>>(0);
            const std::string f = g.st.folder;
            title::begin_work(); // GameBanana puede ir lento: que la consola no se duerma
            app::run_busy(tr_ui("Descargando…", "Downloading…"), [=](const std::atomic<bool>& c) {
                app::set_cancelable(true);
                int said = -1;
                HttpResult h = http_get("https://gamebanana.com/dl/" + std::to_string(o.file), &c, 3600, 0, [&](uint64_t got) {
                    const int p = (int)(std::min<uint64_t>(got, o.size) * 100 / o.size);
                    if (p == said || !got) return;
                    said = p;
                    app::set_busy_msg(tr_ui("Descargando… ", "Downloading… ") + std::to_string(p) + tr_ui(" % de ", "% of ") + mega(o.size));
                });
                if (!h.ok && !(h.status == 403 || h.status == 404 || h.status == 410)) { r->err = h.error; return; }
                if (!h.ok || h.body.size() != o.size || core::sha_hex(h.body.data(), h.body.size()) != o.sha) {
                    r->err = tr_ui("Ese archivo cambió en su página. Bájalo tú de gamebanana.com/mods/", "That file has changed on its page. Get it from gamebanana.com/mods/") + std::to_string(o.page) + tr_ui(" y súbelo con «Agregar un mod».", " and send it with “Add a mod”.");
                    return;
                }
                app::set_busy_msg(tr_ui("Preparando el mod…", "Preparing the mod…"));
                const std::string file = std::string(core::kData) + "/mod.tmp";
                if (!core::write_file(file, h.body)) { r->err = tr_ui("No se pudo escribir en la SD. Revisa el espacio.", "Could not write to the SD card. Check the free space."); return; }
                core::Bytes().swap(h.body);
                *r = mods::add(f, file, name, *n, c, o.extra ? mods::Kind::Extra : mods::Kind::Model, o.page);
                r->left = 0; // los de la lista ya están probados: lo que no se usa no hace falta
                unlink(file.c_str());
            }, [=, this] { title::end_work(); mod_added(*r); });
        });
    }
    // Dirección, número y QR: el celular escanea; en la PC se escribe la dirección y luego el número.
    void link_card(const std::string& url, float x, float y, float w, float h) {
        if (link_of != url) { rd::destroy(link_qr); link_qr = make_qr(("http://" + url).c_str()); link_of = url; }
        const size_t at = url.rfind('/');
        ui::panel(x, y, w, h, 24);
        const float q = std::min(w - 60, h - 180);
        rd::image(link_qr, x + (w - q) / 2, y + 26, q, q, 14);
        float ty = y + 26 + q + 10;
        rd::text(tr_ui("En una PC abre:", "On a computer, open:"), x + w / 2, ty, 17, T.sub, rd::Center, w - 24);
        rd::text(url.substr(0, at), x + w / 2, ty + 22, 23, T.text, rd::Center, w - 24, true);
        rd::text(tr_ui("y escribe el número", "and type the number"), x + w / 2, ty + 54, 17, T.sub, rd::Center, w - 24);
        const std::string n = url.substr(at + 1);
        for (size_t i = 0; i < n.size(); i++) {
            const float bx = x + w / 2 - n.size() * 23.f + i * 46;
            rd::rect(bx + 2, ty + 78, 42, 46, 6, rd::hex(0xF8EBCB));
            rd::stroke(bx + 2, ty + 78, 42, 46, 6, 2, T.accent);
            rd::text(n.substr(i, 1), bx + 23, ty + 82, 28, T.accent, rd::Center, 0, true);
        }
    }
    static constexpr float STEPS = 560; // el panel de los pasos cuando la tarjeta con el QR va a la derecha
    // Un paso numerado; devuelve dónde va el siguiente.
    static float numbered(int k, const std::string& t, float x, float y, float w) {
        rd::circle(x + 17, y + 15, 17, T.accent);
        rd::text(std::to_string(k), x + 17, y + 3, 18, T.on_accent, rd::Center, 0, true);
        return y + std::max(34.f, rd::text_wrap(t, x + 51, y + 2, 20, T.text, w - 51, 28)) + 20;
    }
    void post_screen() {
        const bool pic = post_kind == lan::Photo;
        const bool trees = post_kind == lan::Trees;
        heading(pic ? tr_ui("Subir una portada", "Upload a cover") : trees ? tr_ui("Árboles completos", "Full Trees") : tr_ui("Agregar un mod", "Add a mod"), trees ? tr_ui("Desde la PC, en la misma red que la Switch.", "From your computer, on the same network as the Switch.") : tr_ui("Desde el celular o la PC, en el mismo Wi-Fi que la Switch.", "From your phone or computer, on the same Wi-Fi as the Switch."));
        const float W = STEPS, QX = CX + W + 20, QW = CW - W - 20;
        ui::panel(CX, TOP, W, BOT - TOP, 24);
        float y = TOP + 34;
        int k = 0;
        auto step = [&](const std::string& t) { y = numbered(++k, t, CX + 33, y, W - 69); };
        if (trees) step(tr_ui("En la PC donde preparaste el juego, abre la dirección de la derecha.", "On the computer where you prepared the game, open the address on the right."));
        else step(tr_ui("Escanea el código con la cámara del celular, o abre la dirección en una PC.", "Scan the code with your phone’s camera, or open the address on a computer."));
        if (pic) {
            step(tr_ui("Elige la imagen que quieras: JPG, PNG o una foto.", "Choose any picture: JPG, PNG or a photo."));
            step(tr_ui("Muévela y acércala hasta que te guste, y envíala.", "Move and zoom it until you like it, then send it."));
        } else if (trees) {
            step(tr_ui("Suelta en la página la carpeta romfs de tu copia, la de antes de prepararlo.", "Drop the romfs folder from your copy on the page: the one from before you prepared it."));
            step(tr_ui("Solo se envían 38 archivos pequeños. GonDog los pone y ya.", "Only 38 small files are sent. GonDog does the rest."));
        } else {
            step(tr_ui("Elige el mod como lo descargaste: .zip, .rar o .7z.", "Choose the mod just as you downloaded it: .zip, .rar or .7z."));
            step(tr_ui("GonDog lo prepara y lo agrega al menú del juego.", "GonDog prepares it and adds it to the game’s menu."));
        }
        const uint64_t size = post->size, got = post->got;
        const float bx = CX + 34, bw = W - 68, by = BOT - 76;
        if (size) {
            const float p = (float)((double)got / size);
            rd::rect(bx, by + 34, bw, 14, 7, T.field);
            if (p > 0.01f) ui::bar(bx, by + 31, std::max(24.f, bw * p), 20);
            rd::text(tr_ui("Recibiendo…", "Receiving…"), bx, by, 19, T.sub);
            rd::text(std::to_string((int)(p * 100)) + " %", bx + bw, by, 19, T.text, rd::Right, 0, true);
        } else {
            ui::spinner(bx + 14, by + 34, 13, T.accent);
            rd::text(tr_ui("Esperando…", "Waiting…"), bx + 42, by + 22, 19, T.sub);
        }
        link_card(post_url, QX, TOP, QW, BOT - TOP);
    }

    // ── Mods ──
    static constexpr float MH = 66, MT = TOP + 20, MB = BOT - 20, MW = 476, HH = 38;
    float mod_y(int i) const { return MT + rows[i].y - mod_scroll; }
    float mod_max() const { return std::max(0.f, rows.back().y + MH - (MB - MT)); }
    void load_own() {
        own = g.st.folder.empty() || g.st.title_data ? std::vector<mods::Extra>() : mods::shelf(g.st.folder);
        if (std::any_of(own.begin(), own.end(), [](const mods::Extra& x) { return x.page == mods::kTreesPage; })) g.mods.trees = false;
        rows.assign(1, {-1, nullptr, 0});
        float y = MH + 10;
        for (int extra = 0; extra < 2; extra++) {
            heads[extra] = y;
            y += HH;
            for (size_t i = 0; i < own.size(); i++) if (own[i].extra == (bool)extra) { rows.push_back({(int)i, nullptr, y}); y += MH + 10; }
            if (extra && g.mods.trees && !g.st.title_data) { rows.push_back({-1, &kTreesOffer, y}); y += MH + 10; } // no es un gusto: es lo que falta
            for (auto& o : kOffers) if (o.extra == (bool)extra && !has(own, o)) { rows.push_back({-1, &o, y}); y += MH + 10; }
        }
        mod_at = std::clamp(mod_at, 0, last_mod());
    }
    std::string mod_button() const {
        const mods::Extra* m = own_mod();
        return !m ? offer() ? offer()->file ? tr_ui("Descargar y usar", "Download and use") : tr_ui("Traer de mi PC", "Get from my computer") : tr_ui("Agregar un mod", "Add a mod") : !m->on ? tr_ui("Usar", "Use") : m->extra ? tr_ui("Apagar", "Turn off") : "";
    }
    bool mod_gone() const { const mods::Extra* m = own_mod(); return m && !m->fixed; } // se puede quitar
    void mod_remove() {
        const mods::Extra x = *own_mod();
        app::dialog(tr_ui("¿Quitar ", "Remove ") + x.name + "?", tr_ui("Se borra de la SD y el juego vuelve a usar sus propios archivos. Puedes agregarlo otra vez cuando quieras.", "It is deleted from the SD card and the game goes back to its own files. You can add it again whenever you want."), {tr_ui("Cancelar", "Cancel"), tr_ui("Quitar", "Remove")}, [this, x](int b) {
            if (b != 1) return;
            if (title::running() == title::Game) { app::dialog(tr_ui("No se pudo", "Something went wrong"), tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first.")); return; }
            const bool ok = mods::remove(g.st.folder, x.id);
            if (ok && x.page == mods::kTreesPage) g.mods.trees = true; // se puede traer otra vez
            load_own();
            app::toast(ok ? x.name + tr_ui(" quitado", " removed") : tr_ui("No se pudieron escribir los ajustes.", "Could not save your settings."));
        });
    }
    void mods_press() {
        if (const mods::Extra* m = own_mod()) {
            const mods::Extra x = *m;
            if (x.on && !x.extra) { app::toast(tr_ui("Ya es el que usas. Para cambiarlo, elige otro.", "That’s the one in use. Choose another to change it.")); return; }
            const std::string e = mods::use(g.st.folder, x.id, !x.on);
            load_own();
            if (!e.empty()) app::dialog(tr_ui("No se pudo", "Something went wrong"), e);
            else app::toast(x.name + (x.on ? tr_ui(" apagado", " turned off") : tr_ui(" puesto. Abre Zelda para verlo.", " is on. Open Zelda to see it.")));
            return;
        }
        if (g.st.title_data) { app::dialog(tr_ui("Con este juego no se puede", "Not available for this game"), tr_ui("Tienes Zelda en un solo NSP. Los mods van con el juego en la carpeta de la SD.", "Your Zelda is a single NSP. Mods need the game in the SD card folder.")); return; }
        if (!g.st.installed || !g.mods.version || missing() || g.diet == diet::Halfway || g.diet == diet::Mixed) { app::toast(tr_ui("Primero termina de preparar el juego", "Finish setting up the game first")); return; }
        if (const Offer* o = offer(); o && !o->file) open_post(lan::Trees);
        else if (o) get_offer(*o);
        else open_post(lan::Mod);
    }
    void mods_screen() {
        heading("Mods", tr_ui("Otros personajes, ropa, espadas y escudos.", "Other characters, clothes, swords and shields."));
        const float QX = CX + MW + 20, QW = CW - MW - 20;
        ui::panel(CX, TOP, MW, BOT - TOP, 24);
        ui::panel(QX, TOP, QW, BOT - TOP, 24);
        rd::clip_push(CX + 6, TOP + 10, MW - 12, BOT - TOP - 20);
        for (int extra = 0; extra < 2; extra++) {
            const float y = MT + heads[extra] - mod_scroll, x = CX + 28;
            if (heads[extra] < 0 || y > BOT || y + HH < TOP) continue;
            const std::string t = extra ? "Extras" : "Link";
            rd::text(t, x, y + 3, 20, T.accent, rd::Left, 0, true);
            rd::text(extra ? tr_ui("se suman: pon los que quieras", "they add up: use as many as you like") : tr_ui("se usa uno a la vez", "one at a time"), x + rd::text_w(t, 20, true) + 12, y + 6, 17, T.sub);
        }
        for (int i = 0; i <= last_mod(); i++) {
            const float y = mod_y(i), x = CX + 24, w = MW - 48;
            if (y > BOT || y + MH < TOP) continue;
            rd::rect(x, y, w, MH, 12, T.field);
            if (!i) {
                ui::icon(EN_PC(UG_FOLDER, UG_PHONE), x + 34, y + MH / 2, 30, T.accent);
                rd::text(tr_ui("Agregar un mod", "Add a mod"), x + 66, y + 9, 22, T.text, rd::Left, w - 90, true);
                rd::text(EN_PC(tr_ui("Elígelo, o arrástralo a esta ventana", "Choose it, or drag it onto this window"), tr_ui("Desde el celular o la PC, con un código QR", "From your phone or computer, with a QR code")), x + 66, y + 38, 16, T.sub, rd::Left, w - 90);
            } else if (rows[i].own >= 0) {
                const mods::Extra& o = own[rows[i].own];
                if (o.on) {
                    rd::circle(x + 34, y + MH / 2, 15, T.accent);
                    ui::icon(UG_CHECK, x + 34, y + MH / 2, 20, T.on_accent);
                } else rd::stroke(x + 20, y + MH / 2 - 14, 28, 28, 14, 2.5f, T.sub);
                rd::text(o.name, x + 66, y + 9, 22, T.text, rd::Left, w - 90, true);
                rd::text(o.on ? tr_ui("Puesto", "In use") : o.fixed ? tr_ui("Sin usar", "Not in use") : tr_ui("Guardado, sin usar", "Saved, not in use"), x + 66, y + 38, 16, o.on ? T.accent : T.sub, rd::Left, w - 90);
            } else {
                const Offer& o = *rows[i].get;
                ui::icon(o.extra ? UG_SPARK : UG_USER, x + 34, y + MH / 2, 30, T.sub);
                rd::text(gd_en ? o.en : o.es, x + 66, y + 9, 22, T.text, rd::Left, w - 170, true);
                rd::text(o.file ? tr_ui("De ", "By ") + std::string(o.by) : tr_ui("De tu copia del juego", "From your copy of the game"), x + 66, y + 38, 16, T.sub, rd::Left, w - 90);
                rd::text(mega(o.size), x + w - 20, y + 12, 18, T.sub, rd::Right);
            }
        }
        focus.to(CX + 24, mod_y(mod_at), MW - 48, MH, 12, DT);
        if (in_content) focus.draw();
        rd::clip_pop();
        const float x = QX + 22, w = QW - 44;
        float y = TOP + 22;
        const mods::Extra* m = own_mod();
        const Offer* o = known();
        const std::string l = mod_button();
        if (!l.empty()) ui::button(x, BOT - 20 - BH, w, BH, l, !mod_at ? EN_PC(UG_FOLDER, UG_PHONE) : !m ? UG_SPARK : m->on ? -1 : UG_CHECK, !m || !m->on);
        if (mod_at) {
            if (o && o->file) {
                const float h = w / 1.6f;
                bool waiting = false;
                const rd::Tex* t = photos.get(o->page, waiting);
                rd::rect(x, y, w, h, 12, T.field);
                if (t) rd::image(*t, x, y, w, h, 12);
                else if (waiting) ui::spinner(x + w / 2, y + h / 2, 15, T.accent);
                else rd::text(EN_PC(tr_ui("Sin foto: revisa tu internet", "No picture: check your internet"), tr_ui("Sin foto: revisa el Wi-Fi", "No picture: check the Wi-Fi")), x + w / 2, y + h / 2 - 11, 18, T.sub, rd::Center, w - 20);
                y += h + 14;
            }
            y += rd::text_wrap(m ? m->name : gd_en ? o->en : o->es, x, y, 26, T.accent, w, 32, rd::Left, true) + 2;
            if (o && !o->file) rd::text_wrap(gd_en ? o->what_en : o->what_es, x, y + 12, 19, T.text, w, 26);
            else if (o) {
                rd::text(tr_ui("De ", "By ") + std::string(o->by) + " · gamebanana.com/mods/" + std::to_string(o->page), x, y, 15, T.sub, rd::Left, w);
                rd::text_wrap(gd_en ? o->what_en : o->what_es, x, y + 28, 19, T.text, w, 25);
            } else if (m->fixed) rd::text_wrap(m->id == "link" ? tr_ui("El de siempre, como viene en el juego.", "The usual one, as he comes in the game.") : tr_ui("Juegas con Malon. La prepara GonDog con los archivos del juego.", "You play as Malon. GonDog makes her from the game’s own files."), x, y + 12, 19, T.text, w, 26);
            else rd::text_wrap(tr_ui("Lo subiste tú, así que no hay foto.", "You uploaded this one, so there is no picture."), x, y + 12, 19, T.text, w, 26);
            return;
        }
        y += rd::text_wrap(tr_ui("Con un botón", "With one button"), x, y, 21, T.accent, w, 27, rd::Left, true) + 4;
        y += rd::text_wrap(tr_ui("Los de la lista se descargan de la página de su autor y quedan puestos.", "Those on the list download from their author’s page and are ready to use."), x, y, 18, T.text, w, 24) + 14;
        y += rd::text_wrap(tr_ui("¿Qué son los Extras?", "What are Extras?"), x, y, 21, T.accent, w, 27, rd::Left, true) + 4;
        y += rd::text_wrap(tr_ui("Todo lo que no es Link: espadas, escudos, personajes y enemigos. Se ven con cualquier Link.", "Everything that isn’t Link: swords, shields, characters and enemies. They show with any Link."), x, y, 18, T.text, w, 24) + 14;
        y += rd::text_wrap(tr_ui("Otros que te gusten", "Any others you like"), x, y, 21, T.accent, w, 27, rd::Left, true) + 4;
        rd::text_wrap(tr_ui("Búscalos en gamebanana.com, en Ocarina of Time de Switch 2. Van los que cambian cómo se ve algo; los que cambian cómo se juega, no.", "Find them on gamebanana.com, under Ocarina of Time for Switch 2. Those that change how things look work; those that change how it plays don’t."), x, y, 18, T.text, w, 24);
    }

    // ── Portada ──
    static constexpr int AC = 5; // por fila
    static constexpr float AS = 144, AGX = 28, AGY = 46, AX = CX + 44, AY = TOP + 30, AB = BOT - 62;
    float art_x(int i) const { return AX + (i % AC) * (AS + AGX); }
    float art_y(int i) const { return AY + (i / AC) * (AS + AGY) - art_scroll; }
    void load_arts(const std::string& fresh = "") {
        auto v = std::make_shared<std::vector<cover::Item>>();
        app::run_busy(tr_ui("Buscando portadas…", "Looking for covers…"), [=](const std::atomic<bool>&) { app::set_cancelable(false); *v = cover::list(); }, [=, this] {
            for (auto& a : arts) rd::destroy(a.tex);
            arts.clear();
            arts.push_back({"+", tr_ui("Subir la tuya", "Upload yours"), {}, {}});
            for (auto& i : *v) arts.push_back({i.id, i.name, i.img, i.img.empty() ? rd::Tex{} : decode(i.img.data(), i.img.size())});
            art_now = cover::current();
            art = 0;
            for (size_t i = 0; i < arts.size(); i++) if (arts[i].id == (fresh.empty() ? art_now : fresh)) art = i;
            if (!fresh.empty() && arts[art].id == fresh)
                app::dialog(tr_ui("Ya llegó", "It arrived"), tr_ui("¿La pongo como portada de Zelda?", "Use it as Zelda’s cover?"), {tr_ui("Luego", "Later"), tr_ui("Ponerla", "Use it")}, [this](int b) { if (b == 1) cover_press(); });
        });
    }
    void cover_press() {
        if (EN_PC(true, false)) return;
        if (art >= (int)arts.size()) return;
        if (arts[art].id == "+") { open_post(lan::Photo); return; }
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
            else if (arts[i].id == "+") {
                rd::rect(x, y, AS, AS, 14, T.field);
                rd::stroke(x, y, AS, AS, 14, 2.5f, T.accent);
                ui::icon(EN_PC(UG_FOLDER, UG_PHONE), x + AS / 2, y + AS / 2, 62, T.accent);
            } else {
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
        rd::text(tr_ui("Con «Subir la tuya» mandas cualquier imagen desde el celular o la PC.", "With “Upload yours” you can send any picture from your phone or computer."), CX + CW / 2, BOT - 44, 18, T.sub, rd::Center, CW - 60);
    }
    bool own_art() const { return art < (int)arts.size() && !arts[art].id.compare(0, 4, "mia:"); }
    void cover_delete() {
        const std::string id = arts[art].id, name = arts[art].name;
        app::dialog(tr_ui("¿Borrar ", "Delete ") + name + "?", id == art_now ? tr_ui("Zelda la sigue usando hasta que elijas otra.", "Zelda keeps using it until you choose another.") : tr_ui("Se borra de la SD.", "It is deleted from the SD card."), {tr_ui("Cancelar", "Cancel"), tr_ui("Borrar", "Delete")}, [this, id](int b) {
            if (b == 1 && cover::forget(id)) load_arts();
        });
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
#ifdef GD_PC
        if (rep) {
            char d[4096];
            if (getcwd(d, sizeof(d))) gdpc::abre_carpeta(std::string(d) + "/switch/gondog/reportes");
            gdpc::abre_web(rep_url);
            return;
        }
#endif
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
        ui::button(b.x, b.y, b.w, b.h, tr_ui("Crear reporte", "Create report"), EN_PC(UG_FOLDER, UG_PHONE), ans.what >= 0);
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
        if (EN_PC(true, false)) {
            step("1", tr_ui("El archivo ya está en esta PC: pulsa A, o el botón, para abrir su carpeta y la página de GitHub.", "The file is on this computer: press A, or the button, to open its folder and the GitHub page."));
            step("2", tr_ui("Arrastra el archivo a la página y envíala, o mándaselo a sthifen por donde hablen.", "Drag the file onto the page and submit it, or send it to sthifen wherever you talk."));
            rd::text_wrap(tr_ui("En GitHub lo puede ver cualquiera. No lleva partidas, capturas, cuentas ni archivos del juego.", "Anyone can see reports on GitHub. It excludes save data, screenshots, account information and game files."), CX + 34, y + 6, 18, T.sub, w, 26);
            ui::button(CX + 28, BOT - 28 - BH - 70, CW - 56, BH, tr_ui("Abrir la carpeta y GitHub", "Open the folder and GitHub"), UG_LINK, true);
        } else if (rep_qr) {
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
            rd::text(EN_PC(tr_ui("El archivo:", "The file:"), tr_ui("También quedó en la SD:", "Saved on your SD card")), CX + 34, BOT - 74, 16, T.sub);
            char d[4096] = "";
#ifdef GD_PC
            if (!getcwd(d, sizeof(d))) d[0] = 0;
#endif
            rd::text(d + rep->saved, CX + 34, BOT - 50, 16, T.sub, rd::Left, w);
        }
    }

    // ── Entrada ──
    Hints hints() override {
        if (job) return job->stop ? Hints{} : Hints{{"B", job->pc ? tr_ui("Cancelar", "Cancel") : tr_ui("Pausar", "Pause")}};
        if (box || post) return {{"B", tr_ui("Salir", "Exit")}};
        if (sec == Reports && rep) return {{"B", tr_ui("Listo", "Ready")}};
        if (!in_content && sec == Github) return {{"+", tr_ui("Salir", "Exit")}};
        if (!in_content) return {{"+", tr_ui("Salir", "Exit")}, {"A", sec == UpdateApp ? tr_ui("Actualizar", "Update") : tr_ui("Entrar", "Open")}};
        bool p;
        std::string l = sec == Versions ? version_button(p) : sec == Character ? prepare_button() : sec == Cover && EN_PC(true, false) ? "" : sec == Cover ? (art < (int)arts.size() && arts[art].id == "+" ? tr_ui("Subir", "Upload") : tr_ui("Poner", "Use")) : sec == Mods ? mod_button() : sec == Reports ? (rep_at < 8 ? tr_ui("Elegir", "Select") : rep_at == 8 ? tr_ui("Escribir", "Type") : tr_ui("Crear", "Create report")) : "";
        Hints h{{"B", tr_ui("Menú", "Menu")}};
        if (sec == Versions && max_scroll > 1) h.push_back({"R", tr_ui("Leer más", "Read more")});
        if (sec == Cover && own_art()) h.push_back({"Y", tr_ui("Borrar", "Delete")});
        if (sec == Character && has_rest() && !job && !box) h.push_back({"Y", tr_ui("Los demás shaders", "Remaining shaders")});
        if (sec == Mods && mod_gone()) h.push_back({"Y", tr_ui("Quitar", "Remove")});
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
#ifdef GD_PC
            cable::paciencia(!job->stop && !job->end);
            if (job->end && (job->err.size() || gdpc::pasa_ya())) finish_job(); // «Ya puedes jugar» se dice cuando ya está en la Switch
#else
            if (job->end) finish_job();
#endif
            return;
        }
        if (box) {
            if (app::time() - box_t > 0.25f) { box_t = app::time(); box_has = box->pieces(); }
            // shaders.pack es opcional: si la PC lo está mandando se espera; si no, se sigue sin él.
            if (box->got != box_got) { box_got = box->got; box_at = app::time(); }
            const bool full = std::none_of(box_has.begin(), box_has.end(), [](const files::Piece& p) { return p.state != files::Ok; });
            const bool all = !files::left(box_has) && (full || app::time() - box_at > 8);
            if (all) std::this_thread::sleep_for(std::chrono::milliseconds(1500)); // que la página alcance a leerlo
            if (all || (in.down & B_B)) { close_box(); look_again(all); }
            return;
        }
        if (post) {
            if (post->ready) post_arrived();
            else if (in.down & B_B) close_post();
            return;
        }
        if (sec >= items()) sec = Versions;
        if (sec == Reports && rep) {
            if (in.down & B_B) { close_report(); return; }
            if (EN_PC(true, false) && ((in.down & B_A) || (in.tap && ui::hit(in, CX + 28, BOT - 28 - BH - 70, CW - 56, BH)))) { report_press(); return; }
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
#ifdef GD_PC
            core::write_file(gdpc::casa() + "/language.txt", next);
#endif
            gd_mode = mode;
            gd_en = !gd_use_spanish(mode, gd_system_es);
            list_versions(g);
            own_ready = false; // «Link del juego» va en la lista ya traducido
            scroll = 0;
            if (!g.net_err.empty()) g.net_err = tr_ui("No se pudo obtener la lista. Reintenta.", "Could not load the version list. Try again.");
            app::toast(mode == GD_AUTO
                ? EN_PC(tr_ui("Idioma automático: el de esta PC.", "Auto: same language as your computer."), tr_ui("Idioma automático: el de la consola.", "Auto: same language as your Switch."))
                : tr_ui("GonDog en español", "GonDog in English. The menu inside Zelda is in Spanish for now."));
            return;
        }
        if (sec == Github) people.load();
        if (sec == Cover && EN_PC(false, true) && !arts_ready) { arts_ready = true; load_arts(); return; }
        if (sec == Mods) {
            if (!own_ready) { own_ready = true; load_own(); }
            const Offer* o = known();
            photos.want(o ? o->page : 0);
        }
#ifdef GD_PC
        if ((in.down & B_PLUS) && gdpc::falta()) {
            app::dialog(tr_ui("Falta pasarlo a la Switch", "Not on your Switch yet"), tr_ui("Lo hecho está guardado en esta PC. No abras Zelda hasta terminar de pasarlo.", "Your work is saved on this computer. Don’t open Zelda until it’s copied."), {tr_ui("Salir igual", "Quit anyway"), tr_ui("Pasarlo ahora", "Copy it now")}, [](int b) { if (b == 0) app::quit(); else if (b == 1) gdpc::insiste(); });
            return;
        }
        if ((in.down & B_PLUS) && gdpc::por_instalar()) { app::dialog(tr_ui("Falta un paso en la Switch", "One step left on your Switch"), gdpc::como_instalar(), {tr_ui("Entendido", "OK")}, [](int) { app::quit(); }); return; }
#endif
        if (in.down & B_PLUS) { app::quit(); return; }
        int n = g.ver.size();
        if (!in_content) {
            if ((in.rep & B_DOWN) && sec < items() - 1) sec++;
            if ((in.rep & B_UP) && sec > 0) sec--;
            if (in.down & (B_A | B_RIGHT)) {
                if (sec == UpdateApp) { if (in.down & B_A) update_app(); }
                else in_content = sec != Github;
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
            if (sec == Mods) {
                if (in.rep & B_DOWN) mod_at = std::min(last_mod(), mod_at + 1);
                if (in.rep & B_UP) mod_at = std::max(0, mod_at - 1);
            }
            if (sec == Versions && n) {
                int o = ver;
                if (in.rep & B_DOWN) ver = std::min(n - 1, ver + 1);
                if (in.rep & B_UP) ver = std::max(0, ver - 1);
                if (o != ver) scroll = 0;
            }
            if (in.down & B_A) { press(); return; }
            if (sec == Character && (in.down & B_X) && can_swap()) { swap_shaders(); return; }
            if (sec == Character && (in.down & B_Y) && has_rest()) { rest_shaders(); return; }
            if (sec == Cover && (in.down & B_Y) && own_art()) { cover_delete(); return; }
            if (sec == Mods && (in.down & B_Y) && mod_gone()) { mod_remove(); return; }
        }
        if (sec == Cover && !arts.empty()) {
            const float top = (art / AC) * (AS + AGY), page = AB - AY;
            art_scroll = ui::approach(art_scroll, std::max(0.f, std::clamp(art_scroll, top + AS + AGY - page, top)), 14, in.dt);
        }
        if (sec == Mods) {
            if (in.touch_start) mod_drag = mod_scroll;
            if (in.dragging && in.sx > CX && in.sx < CX + MW) {
                mod_scroll = std::clamp(mod_drag - (in.ty - in.sy), 0.f, mod_max());
                while (mod_at < last_mod() && mod_y(mod_at) < MT) mod_at++;
                while (mod_at > 0 && mod_y(mod_at) + MH > MB) mod_at--;
            } else {
                const bool under = rows[mod_at].y - HH == heads[0] || rows[mod_at].y - HH == heads[1]; // con su título
                const float at = rows[mod_at].y, page = MB - MT;
                const float to = std::clamp(mod_scroll, std::max(0.f, at + MH - page), at - (under ? HH : 0));
                if (to != mod_scroll) mod_scroll = ui::approach(mod_scroll, to, 14, in.dt);
                mod_scroll = std::min(mod_scroll, mod_max());
            }
        }
        if (in.wheel) { // la rueda mueve lo que se está viendo
            if (sec == Versions) scroll -= in.wheel * 60;
            else if (sec == Mods) { mod_at = std::clamp(mod_at - (in.wheel > 0 ? 1 : -1), 0, last_mod()); in_content = true; }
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
            if (sec == Mods) {
                for (int i = 0; i <= last_mod(); i++)
                    if (in.ty > TOP && in.ty < BOT && ui::hit(in, CX + 24, mod_y(i), MW - 48, MH)) { // el primer toque lo muestra; el segundo, o el botón, lo usa
                        const bool again = mod_at == i && in_content;
                        mod_at = i;
                        in_content = true;
                        if (again) mods_press();
                        return;
                    }
                if (in_content && !mod_button().empty() && ui::hit(in, CX + MW + 42, BOT - 20 - BH, CW - MW - 64, BH)) mods_press();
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
            if (sec != Github && ui::hit(in, x + 28, BOT - 28 - BH, w - 56, BH)) { in_content = true; press(); }
        }
    }
    void finish_job() {
        if (job->th.joinable()) job->th.join();
        const std::string err = job->err;
        const bool fixed = job->fixed, stopped = job->stop, pc = job->pc != nullptr, shaders = job->steps[job->at] >= Work::Shade, rest = job->steps[job->at] == Work::Rest;
        const unsigned skipped = job->skipped;
        if (job->began) {
            g.st = job->after.st;
            g.diet = job->after.diet;
            g.mods = job->after.mods;
            g.fast = job->after.fast;
            g.files = job->after.files;
        }
        job.reset();
        const std::string half = g.diet == diet::Halfway || (fixed && g.diet != diet::Done) ? EN_PC(cable::modo() == cable::Switch, false) ? tr_ui("La Switch sigue como estaba. Vuelve aquí para terminar. ", "Your Switch is unchanged. Come back here to finish. ") : tr_ui("No abras el juego todavía: vuelve aquí para terminar. ", "Don’t open the game yet: come back here to finish. ") : "";
#ifdef GD_PC
        if (err.empty() && gdpc::falta()) { app::toast(tr_ui("Falta pasarlo a la Switch", "Not on your Switch yet")); return; }
        if (err.empty() && half.empty() && gdpc::por_instalar()) { app::dialog(stopped ? tr_ui("En pausa", "Paused") : tr_ui("Falta un paso en la Switch", "One step left on your Switch"), gdpc::como_instalar()); return; }
#endif
        if (!err.empty()) app::dialog(pc ? tr_ui("No se pudo agregar", "Could not add extras") : tr_ui("No se pudo terminar", "Could not finish"), half + err);
        else if (stopped && pc) app::toast(tr_ui("Detenido", "Stopped"));
        else if (stopped && rest && half.empty()) app::dialog(tr_ui("Ya puedes jugar", "You can play now"), tr_ui("Dentro de Zelda, pulsa + y − a la vez y elige Aventura, la recomendada. Los shaders que faltan siguen donde quedaron: botón Y, aquí mismo.", "In Zelda, press + and − together and choose Aventura, the recommended quality. The remaining shaders continue where they stopped: press Y on this screen."));
        else if (stopped) app::dialog(tr_ui("En pausa", "Paused"), half.empty() ? tr_ui("Puedes jugar. La próxima vez sigue donde quedó.", "You can play. Next time it continues where it stopped.") : half);
        else if (g.fast.state == rapidos::LowMemory) app::dialog(tr_ui("Falta un paso: los shaders", "One step left: shaders"), memory_note());
        else if (only_pc())
            app::dialog(tr_ui("Listo", "Ready"), tr_ui("Ya puedes jugar. Si quieres las texturas altas y el suelo nítido, faltan dos archivos de tu PC.", "You can play now. If you want the high-resolution textures and the sharp ground, two files from your computer are needed."),
                        {tr_ui("Luego", "Later"), tr_ui("Agregar", "Add")}, [this](int b) { if (b == 1) prepare(); });
        else if (shaders && has_rest())
            app::dialog(tr_ui("Ya puedes jugar", "You can play now"), tr_ui("Los shaders que más se usan ya están. Dentro de Zelda, pulsa + y − a la vez y elige Aventura, la recomendada. Los demás son opcionales: botón Y, aquí mismo.", "The most used shaders are ready. In Zelda, press + and − together and choose Aventura, the recommended quality. The rest are optional: press Y on this screen."));
        else app::dialog(tr_ui("Listo", "Ready"), (shaders && skipped ? std::to_string(skipped) + tr_ui(" shaders no salieron y quedaron como estaban. ", " shaders couldn’t be made and stayed as they were. ") : std::string()) + tr_ui("Ya puedes jugar. Dentro de Zelda, pulsa + y − a la vez y elige Aventura, la recomendada.", "You can play now. In Zelda, press + and − together and choose Aventura, the recommended quality."));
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
        if (EN_PC(!g.st.edited && g.st.pending.empty(), true)) rd::text(tr_ui("Instalada", "Installed"), 48, 592, 16, T.sub); // en la PC, debajo va la conexión
        rd::text(g.st.label.empty() ? "…" : gd_label(g.st.label), 48, 612, 22, T.text, rd::Left, 224, true);
        if (g.st.edited || !g.st.pending.empty())
            rd::text(g.st.pending.empty() ? tr_ui("Con ajustes propios", "Custom settings") : tr_ui("Cambio a medias", "Version change interrupted"), 48, EN_PC(592, 644), 15, warn(), rd::Left, 224);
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
            rd::text(tr_ui("Falta un paso en tu PC", "One step on your computer"), x, y, 30, T.text, rd::Left, w, true);
            const bool one = job->pc->names.find(' ') == std::string::npos;
            float py = y + 62;
            py = numbered(1, tr_ui("En la PC abre la dirección de la derecha y escribe el número. Van en el mismo Wi-Fi.", "On your computer, open the address on the right and type the number. Use the same Wi-Fi for both."), x - 7, py, w + 7);
            py = numbered(2, (one ? tr_ui("Suelta ahí el archivo ", "Drop this file there: ") : tr_ui("Suelta ahí solo los archivos ", "Drop only these files there: ")) + job->pc->names + tr_ui(". Están en la carpeta romfs.o2n-image original.", ". They are in the original romfs.o2n-image folder."), x - 7, py, w + 7);
            rd::text_wrap(tr_ui("NO los copies a la SD: el juego dejaría de abrir.", "Do NOT copy them to the SD card, or the game won’t start."), x + 44, py - 4, 18, warn(), w - 44, 26);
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
        else if (job->from_t && now - job->from_t > 20 && d > job->from + (step >= Work::Shade ? 300 : 0)) { // los primeros shaders son los más lentos: con ellos saldrían días
            int m = (int)((double)(t - d) * (now - job->from_t) / (d - job->from) / 60) + 1;
            if (m < 60) snprintf(tm, sizeof(tm), tr_ui("Faltan unos %d min", "About %d min left"), m);
            else snprintf(tm, sizeof(tm), tr_ui("Faltan unas %d h %02d min", "About %d h %02d min left"), m / 60, m % 60);
        }
        const char* names[] = {tr_ui("Reparando", "Repairing game files…"), tr_ui("Agregando adicionales", "Adding extras"), tr_ui("Aligerando el juego", "Making the game lighter"), tr_ui("Dejando más memoria libre", "Freeing up memory"), tr_ui("Haciendo los shaders", "Making shaders"), tr_ui("Haciendo los demás shaders", "Making the remaining shaders")};
        const bool suelto = EN_PC(cable::esperando(), false);
        rd::text(job->stop ? tr_ui("Pausando…", "Pausing…") : suelto ? tr_ui("Se soltó el cable", "The cable came loose") : last ? tr_ui("Últimos ajustes…", "Finishing up…") : t ? names[step] : tr_ui("Leyendo el juego…", "Reading the game…"), x, y, 30, T.text, rd::Left, 0, true);
        if (job->steps.size() > 1) rd::text(tr_ui("Paso ", "Step ") + std::to_string(at + 1) + tr_ui(" de ", " of ") + std::to_string(job->steps.size()), x + w, y + 8, 20, T.sub, rd::Right);
        rd::text(suelto ? tr_ui("Vuelve a conectarlo con DBI abierto: sigue solo.", "Reconnect it with DBI open: it continues by itself.") : job->stop && step >= Work::Shade ? tr_ui("Termina los que tiene a medias: puede tardar un par de minutos.", "Finishing the ones in progress: this can take a couple of minutes.") : EN_PC(true, false) ? (last ? tr_ui("Ya casi.", "Almost done.") : step >= Work::Shade ? tr_ui("Los hace esta PC con todos sus núcleos. Con B pausas y otro día sigue donde quedó.", "This computer makes them with all its cores. Press B to pause and continue another day.") : cable::modo() == cable::Switch ? tr_ui("Se hace en esta PC y al final se pasa a la Switch. No la desconectes.", "It is done on this computer and copied to your Switch at the end. Keep it connected.") : tr_ui("No saques la tarjeta.", "Don’t remove the card.")) : last ? tr_ui("Ya casi. Puede tardar un poco: no apagues la consola.", "Almost done. This may take a while: don’t turn off the console.") : step == Work::Rest ? tr_ui("Ya puedes jugar: pausa con B cuando quieras. Estos son de lugares a los que casi no se entra.", "You can play now: press B to pause any time. These are for places you rarely visit.") : step >= Work::Shade ? tr_ui("Déjala enchufada y con esta pantalla abierta. Con B pausas y otro día sigue donde quedó.", "Keep it plugged in with this screen open. Press B to pause and continue another day.") : tr_ui("No apagues la consola. Mejor si está cargando.", "Don’t turn off the console. Keep it charging if you can."), x, y + 48, 19, T.sub, rd::Left, w);
        rd::rect(x, y + 120, w, 16, 8, T.field);
        if (job->bar > 0.004f) ui::bar(x, y + 116, std::max(24.f, w * job->bar), 24);
        rd::text(pc, x, y + 154, 22, T.text, rd::Left, 0, true);
        rd::text(tm, x + w, y + 154, 22, T.sub, rd::Right);
        if (step >= Work::Shade && t) rd::text(std::to_string(d) + tr_ui(" de ", " of ") + std::to_string(t), x + w / 2, y + 154, 22, T.sub, rd::Center);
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
        const bool ok = p.state == files::Ok, maybe = p.extra && p.state == files::Missing;
        const rd::Color c = ok ? T.accent : maybe ? T.sub : warn();
        const float w = rd::text_w(p.name(), 18, true) + 52;
        rd::rect(x, y, w, 32, 4, rd::hex(0xF8EBCB));
        rd::stroke(x, y, w, 32, 4, ok ? 1.5f : 2.5f, c);
        if (ok) ui::icon(UG_CHECK, x + 20, y + 16, 20, c);
        else if (maybe) rd::text("?", x + 20, y + 3, 18, c, rd::Center, 0, true);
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
        if (std::any_of(v.begin(), v.end(), [](const files::Piece& p) { return p.extra && p.state == files::Missing; })) rd::text(EN_PC(tr_ui("opcional: sin él, GonDog hace todos los shaders, casi una hora", "optional: without it GonDog makes every shader, almost an hour"), tr_ui("opcional: sin él, GonDog hace todos los shaders, unas tres horas", "optional: without it GonDog makes every shader, about three hours")), after, y + 219, 16, T.sub);
        for (auto& p : v) if (p.path == "movies.pack" && p.state != files::Ok) { float px = after; paper(px, y + 212, p); }
    }
    void files_screen(float x, float y, float w) {
        const auto& v = box ? box_has : g.files;
        const size_t n = files::left(v);
        const std::string count = n == 1 ? tr_ui("Falta 1 archivo", "1 file missing") : (gd_en ? "" : "Faltan ") + std::to_string(n) + tr_ui(" archivos", " files missing");
        if (box) {
            rd::text(count, x, y, 30, T.text, rd::Left, w, true);
            float py = y + 62;
            py = numbered(1, tr_ui("En la PC abre la dirección de la derecha y escribe el número. Van en el mismo Wi-Fi.", "On your computer, open the address on the right and type the number. Use the same Wi-Fi for both."), x - 7, py, w + 7);
            py = numbered(2, tr_ui("Suelta ahí la carpeta de tu juego. Cada archivo se guarda solo donde va.", "Drop your game folder there. Each file is saved in the right place."), x - 7, py, w + 7);
            float px = x;
            for (auto& p : v) {
                if (p.path == "movies.pack" && p.state == files::Ok) continue;
                if (px > x && px + rd::text_w(p.name(), 18, true) + 52 > x + w) { px = x; py += 42; }
                paper(px, py + 4, p);
            }
        } else {
            rd::text(count, x, y, 30, T.text, rd::Left, w, true);
            bool bad = false;
            std::string why = g.st.only_title ? tr_ui("Tu Zelda es un solo NSP viejo. Para actualizarlo, los archivos de tu copia van aquí:", "Your Zelda is an old single NSP. To update it, the files from your copy go here:")
                                              : tr_ui("Son de tu propia copia del juego. Van aquí, con estos nombres:", "They come from your own copy of the game. They go here, with these names:");
            for (auto& p : v) if (p.state == files::Bad) { why = p.why; bad = true; break; }
            rd::text(why, x, y + 48, 19, bad ? warn() : T.sub, rd::Left, w);
        }
        if (!box) tree(x, y + 104, v);
        if (box) {
            const float by = BOT - 46;
            const std::string now = box->now();
            ui::spinner(x + 14, by + 12, 12, T.accent);
            char mb[32];
            snprintf(mb, sizeof(mb), "%.1f GB", box->got / 1073741824.0);
            rd::text(now.empty() ? tr_ui("Esperando a tu PC…", "Waiting for your computer…") : tr_ui("Recibiendo ", "Receiving ") + now + " · " + mb, x + 42, by, 19, T.sub, rd::Left, w - 42);
        }
    }
    void character() {
        heading(tr_ui("Preparar el juego", "Set up the game"), tr_ui("Un botón hace todo lo que falta, y nada más.", "One button does everything that’s left, and nothing else."));
        // Mientras espera archivos de la PC o el celular, la dirección va a la derecha con su QR.
        const std::string link = job ? (job->pc && !job->pc->ready() ? job->url : "") : box ? box_url : "";
        const float pw = link.empty() ? CW : STEPS;
        ui::panel(CX, TOP, pw, BOT - TOP, 24);
        if (!link.empty()) link_card(link, CX + STEPS + 20, TOP, CW - STEPS - 20, BOT - TOP);
        float x = CX + 40, y = TOP + 30, w = pw - 80;
        if (working(x, y, w)) return;
        const std::string l = prepare_button();
        if (g.st.label.empty()) { ui::spinner(CX + CW / 2, TOP + 200, 18, T.accent); return; }
        if (missing()) files_screen(x, y, w);
        else {
            const mods::Info& m = g.mods;
            const bool light = g.diet == diet::Done || g.diet == diet::Outdated, lost = light && (m.have & 6) != 6, low = g.fast.state == rapidos::LowMemory;
            std::string a = tr_ui("Listo", "Ready"), b = tr_ui("Dentro de Zelda, pulsa + y − a la vez y elige Aventura, la recomendada.", "In Zelda, press + and − together and choose Aventura, the recommended quality.");
            if (g.st.title_data && g.st.behind) { a = tr_ui("Hay una versión nueva", "New version available"); b = core::needs_nsp(); }
            else if (g.st.title_data) b = tr_ui("Tienes el juego en un solo NSP: ya viene preparado.", "Your game is a single NSP: it is already set up.");
            else if (g.diet == diet::Halfway) { a = tr_ui("Falta terminar", "Not finished yet"); b = tr_ui("Se cortó a la mitad. Termínalo antes de abrir el juego.", "It was interrupted. Finish it before opening the game."); }
            else if (g.diet == diet::Mixed) { a = tr_ui("Hay archivos revueltos", "Some files are mixed"); b = tr_ui("Unos son de antes de comprimir y otros de después: así el juego no abre. Se repara aquí, sin PC.", "Some are from before compression and others from after, so the game won’t start. GonDog can fix it here, without a computer."); }
            else if (must_update()) { a = tr_ui("Hay una versión nueva", "New version available"); b = tr_ui("Primero actualiza a la versión nueva y luego hace lo demás.", "First it updates to the new version, then it does the rest."); }
            else if (todo()) { a = tr_ui("Falta preparar", "Setup needed"); b = tr_ui("Lo que ya está hecho no se repite.", "Steps already done are not repeated."); }
            else if (low) { a = tr_ui("Falta un paso: los shaders", "One step left: shaders"); b = memory_note(); }
            else if (only_pc()) { a = tr_ui("Ya puedes jugar", "You can play now"); b = EN_PC(tr_ui("Las texturas altas y el suelo se borraron al aligerar. Se agregan de tu carpeta original.", "High-resolution textures and the ground were removed to make the game lighter. Add them from your original folder."), tr_ui("Las texturas altas y el suelo se borraron al aligerar. Se agregan con tu PC, por Wi-Fi.", "High-resolution textures and the ground were removed to make the game lighter. Add them from your computer over Wi-Fi.")); }
            rd::text(a, x, y, 30, a == tr_ui("Listo", "Ready") ? T.accent : T.text, rd::Left, w, true);
            rd::text_wrap(b, x, y + 44, 19, T.sub, w, 25);
            struct Row { const char* name; int is; std::string note; }; // 3 opcional, 2 listo, 1 falta, 0 no se puede aún
            const auto have = [&](unsigned k) { return m.have & k ? 2 : 1; };
            const uint32_t n = g.fast.need;
            const Row rows[] = {
                {tr_ui("Archivos del juego", "Game files"), 2, ""},
                {tr_ui("Versión del port", "Port version"), must_install() || must_update() ? 1 : 2, must_update() ? tr_ui("Actualizar", "Update") : ""},
                {tr_ui("Árboles de cerca", "Nearby trees"), m.trees && !g.st.title_data ? 3 : 2, tr_ui("Opcional", "Optional")},
                {tr_ui("Jugar con Malon", "Play as Malon"), have(mods::Malon), ""},
                {tr_ui("Link con texturas altas", "High-resolution Link"), have(mods::Hd), g.st.from_title && !m.inside && !(m.have & mods::Hd) ? tr_ui("Solo con carpetas", "Folders only") : lost && !(m.have & mods::Hd) ? EN_PC(tr_ui("Con la carpeta original", "With original folder"), tr_ui("Con tu PC", "With computer")) : ""},
                {tr_ui("Suelo nítido", "Sharp ground"), have(mods::Floor), g.st.from_title && !m.inside && !(m.have & mods::Floor) ? tr_ui("Solo con carpetas", "Folders only") : lost && !(m.have & mods::Floor) ? EN_PC(tr_ui("Con la carpeta original", "With original folder"), tr_ui("Con tu PC", "With computer")) : ""},
                {tr_ui("Juego más ligero", "Lighter game"), g.diet == diet::Done || g.diet == diet::InTitle || g.diet == diet::NotNeeded ? 2 : 1, g.diet == diet::Outdated ? tr_ui("Hay una mejora", "Update available") : ""},
                {tr_ui("Más memoria para el juego", "More memory for the game"), m.keys ? 2 : 1, ""},
                {tr_ui("Shaders rápidos", "Fast shaders"), g.fast.state == rapidos::Done || g.fast.state == rapidos::Other ? 2 : 1,
                 g.fast.state == rapidos::Other ? tr_ui("Tienes otros", "Using yours") : low ? tr_ui("Falta memoria", "Low memory") : g.fast.state == rapidos::Halfway ? tr_ui("Faltan ", "Missing: ") + std::to_string(n) : n && n < g.fast.total ? tr_ui("Actualizar ", "Update ") + std::to_string(n) : g.fast.failed ? std::to_string(g.fast.failed) + (g.fast.failed == 1 ? tr_ui(" usa el original", " uses the original") : tr_ui(" usan el original", " use the original")) : g.fast.rest && g.fast.state == rapidos::Done ? tr_ui("Listo. Opcionales: ", "Ready. Optional: ") + std::to_string(g.fast.rest) : ""},
            };
            for (int i = 0; i < 9; i++) {
                const float ly = y + 102 + i * 31;
                const Row& r = rows[i];
                if (r.is == 3) rd::circle(x + 14, ly + 14, 6, T.sub);
                else if (r.is == 2) ui::icon(UG_CHECK, x + 14, ly + 14, 24, T.accent);
                else rd::circle(x + 14, ly + 14, 6, warn());
                rd::text(r.name, x + 42, ly, 20, T.text, rd::Left, w - 260);
                rd::text(!r.note.empty() && (r.is != 2 || &r != &rows[2]) ? r.note : r.is == 2 ? tr_ui("Listo", "Ready") : tr_ui("Falta", "Missing"), x + w, ly + 2, 18, r.is >= 2 ? T.sub : warn(), rd::Right, 220);
            }
        }
        if (l.empty() || box) return;
        ui::button(CX + 28, BOT - 28 - BH, CW - 56, BH, l, missing() ? UG_LINK : UG_SPARK, true);
        focus.to(CX + 28, BOT - 28 - BH, CW - 56, BH, BH / 2, DT);
        if (in_content) focus.draw();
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
        if (post) post_screen();
        else if (sec == Character) character();
        else if (sec == Cover && EN_PC(true, false)) {
            heading(tr_ui("Portada", "Cover"), tr_ui("El ícono de Zelda en el menú HOME.", "Zelda’s icon in the HOME Menu."));
            ui::panel(CX, TOP, CW, BOT - TOP, 24);
            ui::icon(UG_PHOTO, CX + CW / 2, TOP + 170, 90, T.sub);
            rd::text(tr_ui("Se cambia desde la Switch", "Change it on your Switch"), CX + CW / 2, TOP + 250, 28, T.text, rd::Center, 0, true);
            rd::text_wrap(tr_ui("Abre GonDog en la consola y entra a Portada: ahí están las que trae y puedes subir la tuya con el celular.", "Open GonDog on the console and go to Cover: you’ll find the included ones and you can upload yours with your phone."), CX + CW / 2, TOP + 300, 20, T.sub, 620, 29, rd::Center);
        }
        else if (sec == Cover) covers();
        else if (sec == Mods) mods_screen();
        else if (sec == Reports) reports();
        else if (sec == Github) github();
        else if (sec == UpdateApp) {
            heading(tr_ui("Actualizar app", "Update app"), EN_PC(tr_ui("Hay una versión más nueva de GonDog. Se descarga de la página.", "A newer version of GonDog is available. Download it from the page."), tr_ui("Hay una versión más nueva de GonDog. Se cierra y se vuelve a abrir sola.", "A newer version of GonDog is available. It closes and opens again by itself.")));
        } else versions();
    }
};
} // namespace

Screen* make_home_screen() { return new Home; }
