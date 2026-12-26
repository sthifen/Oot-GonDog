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
#include "logo.inc"
#include "net.hpp"
#include "report.hpp"
#include "qrcodegen.h"

using ui::T;

namespace {
constexpr float DT = 1 / 60.f;
constexpr float CX = 328, CW = 920, TOP = 116, BOT = 628; // área de la derecha
enum Section { Versions, Textures, Reports, Github, UpdateApp };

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
    std::string net_err, self_sha;
} g;

rd::Color warn() { return rd::hex(T.dark ? 0xFBBF24 : 0xB45309); }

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

void list_versions(Model& m) {
    m.ver.clear();
    const core::Release* top = core::newest(m.rel);
    for (auto& r : m.rel) {
        Version v;
        v.rel = r;
        v.name = r.name;
        v.notes = r.notes;
        v.published = true;
        v.best = &r == top;
        v.installed = m.st.installed && r.tag == m.st.tag;
        v.sub = v.best ? "Recomendada" : r.old ? "Vieja" : r.date;
        m.ver.push_back(v);
    }
    // Lo que no está publicado también se puede elegir: queda guardado al cambiar de versión.
    size_t at = 0;
    std::vector<std::string> seen;
    auto add = [&](const std::string& name, const std::string& backup, bool inst) {
        Version v;
        v.name = name;
        v.backup = backup;
        v.installed = inst;
        v.sub = inst ? "Sin publicar" : "Guardada aquí";
        v.notes = {{'p', inst ? "Es la que tienes. No está publicada en GitHub: al cambiar de versión se guarda aquí."
                              : "No está publicada en GitHub. Se guardó en tu consola, con sus ajustes, al cambiar de versión."}};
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
void load_local(Model& m) {
    core::trace("leer version instalada");
    m.st = core::status();
    core::trace("revisar texturas");
    m.diet = diet::check(m.st.folder);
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
                if (!ok) err = r.ok ? "GitHub respondió algo inesperado." : r.error;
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
    diet::Result res;
    std::thread th;
    float t0 = app::time(), bar = 0;
    Compress() {
        std::string f = g.st.folder;
        th = std::thread([this, f] { res = diet::run(f, done, total, stop); end = true; });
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
        app::run_busy("Buscando versiones…",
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
                    else if (r.status == 403 || r.status == 429) r.error = "GitHub limitó las consultas de tu red. Prueba en una hora o con otra red.";
                }
                app::set_cancelable(false);
                if (!r.ok) m->net_err = r.error;
                else core::parse_releases(r.body, m->rel, m->net_err);
                load_local(*m);
            },
            [=, this] {
                core::trace("mostrar");
                g = *m;
                select_best();
                if (!g.st.pending.empty())
                    app::dialog("Un cambio quedó a medias", "Puedo dejar el juego como estaba antes.", {"Luego", "Restaurar"},
                                [this](int b) { if (b == 1) restore(g.st.pending, "Todo quedó como antes"); });
                else if (g.diet == diet::Halfway)
                    app::dialog("La compresión se cortó", "No abras el juego todavía: hay que terminarla.", {"Luego", "Terminar"},
                                [this](int b) { if (b == 1) compress(); });
                else if (!g.st.was.empty()) changed_outside();
                else if (g.st.new_packs) warn_packs(nullptr);
                else if (new_app())
                    app::dialog("Hay una versión nueva de GonDog", "Se descarga, se cierra y se vuelve a abrir sola.",
                                {"Luego", "Actualizar"}, [this](int b) { if (b == 1) update_app(); });
                else announce();
            });
    }
    // Las versiones de prueba de Ounce2NX usan el mismo título y la misma carpeta: una reemplaza a la otra.
    void changed_outside() {
        const core::Release* old = nullptr;
        for (auto& r : g.rel)
            if (!g.st.was_tag.empty() && r.tag == g.st.was_tag) old = &r;
        app::dialog("Otro programa cambió Zelda",
                    "Tenías " + g.st.was + " y ahora hay " + (g.st.label == "Otra versión" ? "otra versión, quizás una de Ounce2NX." : g.st.label + ".") +
                        (old ? " ¿La pongo otra vez? La actual se guarda." : ""),
                    {"Dejar la actual", old ? "Volver a " + old->name : "Ver versiones"}, [this, r = old ? *old : core::Release{}](int b) {
                        if (b == 0) { core::accept_change(); g.st.was.clear(); }
                        else if (r.tag.empty()) { sec = Versions; in_content = true; }
                        else change(r.name + " instalada", [r](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    void warn_packs(std::function<void()> go) {
        app::dialog("Tus shaders son de otra versión",
                    "El Ounce2NX normal no sabe hacer los de Zelda. Hazlos con la versión para Zelda (arthur-moebios).",
                    go ? std::vector<std::string>{"Cancelar", "Instalar igual"} : std::vector<std::string>{"Entendido"},
                    [go](int b) { if (go && b == 1) go(); }, 0);
    }
    // Solo si lo instalado está publicado: una versión propia puede ser más nueva que la recomendada.
    void announce() {
        const core::Release* top = core::newest(g.rel);
        if (!top || !g.st.installed || g.st.tag.empty() || g.st.tag == top->tag) return;
        app::dialog("Hay una versión nueva: " + top->name, "Mira qué trae e instálala cuando quieras.", {"Luego", "Ver"},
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
        app::run_busy("Preparando…",
            [=](const std::atomic<bool>& cancel) {
                *ok = work(cancel, [](const std::string& s) {
                    app::set_cancelable(s.compare(0, 11, "Descargando") == 0);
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
                    if (*err == "Cancelado.") app::toast(*err);
                    else app::dialog("No se pudo", *err);
                } else if (g.diet == diet::Ready || g.diet == diet::Outdated) {
                    app::dialog(msg, "Falta comprimir las texturas: el juego usa menos memoria y se ve casi igual.", {"Ahora no", "Ver"},
                                [this](int b) { if (b == 1) { sec = Textures; in_content = true; } });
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
        if (g.st.folder.empty()) {
            app::dialog("Falta el juego", "Primero necesitas tener el juego funcionando con tu propia copia.");
            return;
        }
        app::dialog((v.installed ? "Reponer ajustes de " : "Instalar ") + v.name,
                    std::string(v.rel.old ? "Es una versión vieja y puede fallar. " : "") + "Tus partidas no se tocan.",
                    {"Cancelar", v.installed ? "Reponer" : "Instalar"}, [this, v](int b) {
                        if (b != 1) return;
                        if (!v.published) restore(v.backup, v.name + " instalada");
                        else change(v.name + " instalada", [r = v.rel](auto& c, auto& say, auto& e) { return core::install_release(r, c, say, e); });
                    });
    }
    void compress() {
        sec = Textures;
        in_content = true;
        job = std::make_unique<Compress>();
    }
    void update_app() {
        const core::Release* r = core::newest_app(g.rel);
        if (!r) return;
        auto nro = std::make_shared<core::Bytes>();
        auto err = std::make_shared<std::string>();
        core::Asset a = r->app;
        app::run_busy("Descargando la app…",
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
        if (g.ver.empty()) return "Buscar otra vez";
        const Version& v = g.ver[ver];
        if (v.installed) return v.published && g.st.edited ? "Reponer ajustes" : "";
        return v.best && !g.st.tag.empty() ? "Actualizar" : "Instalar";
    }
    static std::string texture_button() {
        return g.diet == diet::Ready ? "Comprimir" : g.diet == diet::Outdated ? "Actualizar" : g.diet == diet::Halfway ? "Terminar" : "";
    }
    void press() {
        bool p;
        if (sec == Versions) {
            if (g.ver.empty()) refresh();
            else if (!version_button(p).empty()) install(g.ver[ver]);
        } else if (sec == Textures && !job && !texture_button().empty()) {
            if (g.diet == diet::Ready)
                app::dialog("Comprimir texturas",
                            "Tarda varios minutos. No se puede deshacer desde aquí: tendrías que copiar otra vez el juego a la SD.",
                            {"Ahora no", "Comprimir"}, [this](int b) { if (b == 1) compress(); });
            else compress();
        } else if (sec == Reports) report_press();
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
            if (plat::keyboard("¿Dónde o qué estabas haciendo?", "Por ejemplo: al entrar al bosque", ans.where, t, 160)) {
                for (auto& c : t) if ((unsigned char)c < 32) c = ' ';
                ans.where = t;
            }
            return;
        }
        if (ans.what < 0) { app::toast("Elige qué pasó"); rep_at = 0; return; }
        auto r = std::make_shared<report::Report>();
        auto err = std::make_shared<std::string>();
        app::run_busy("Juntando los registros…",
            [=, this](const std::atomic<bool>&) { app::set_cancelable(false); report::make(ans, g.st, g.diet, *r, *err); },
            [=, this] {
                if (!err->empty()) { app::dialog("No se pudo", *err); return; }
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
        heading("Reportar", "Cuéntame qué pasó antes de volver a jugar: solo se guardan las dos últimas partidas.");
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        const float x = CX + 32;
        rd::text("¿Qué pasó?", x, TOP + 22, 20, T.text, rd::Left, 0, true);
        rd::text("¿Cuándo?", x, TOP + 180, 20, T.text, rd::Left, 0, true);
        rd::text("¿Dónde o qué estabas haciendo?", x, TOP + 276, 20, T.text, rd::Left, 0, true);
        for (int i = 0; i < 8; i++) {
            Box b = rep_box(i);
            ui::chip(b.x, b.y, b.w, b.h, i < 6 ? report::kWhat[i] : i == 6 ? "La última vez que jugué" : "La vez anterior",
                     i < 6 ? ans.what == i : ans.before == (i == 7));
        }
        Box f = rep_box(8);
        rd::rect(f.x, f.y, f.w, f.h, 16, T.field);
        rd::text(ans.where.empty() ? "Toca para escribir (opcional)" : ans.where, f.x + 20, f.y + 15, 19, ans.where.empty() ? T.sub : T.text, rd::Left, f.w - 40);
        rd::text("Lleva los registros, los ajustes del juego y el modelo de consola. Nada personal.", x, TOP + 385, 16, T.sub, rd::Left, CW - 64);
        Box b = rep_box(9);
        ui::button(b.x, b.y, b.w, b.h, "Crear reporte", UG_PHONE, ans.what >= 0);
        Box o = rep_box(rep_at);
        focus.to(o.x, o.y, o.w, o.h, rep_at == 8 ? 16 : o.h / 2, DT);
        if (in_content) focus.draw();
    }
    void report_ready() {
        heading("Reporte listo", rep->title);
        const float W = 500, QX = CX + W + 20, QW = CW - W - 20;
        ui::panel(CX, TOP, rep_qr ? W : CW, BOT - TOP, 24);
        float y = TOP + 32, w = (rep_qr ? W : CW) - 64;
        auto step = [&](const char* n, const std::string& t) {
            rd::circle(CX + 50, y + 15, 17, T.accent);
            rd::text(n, CX + 50, y + 3, 18, T.on_accent, rd::Center, 0, true);
            y += std::max(34.f, rd::text_wrap(t, CX + 84, y + 2, 20, T.text, w - 52, 28)) + 20;
        };
        if (rep_qr) {
            step("1", "Conecta el celular al mismo Wi-Fi que la consola.");
            step("2", "Escanea el código con la cámara.");
            step("3", "Descarga el archivo y envíaselo a sthifen, o crea el reporte en GitHub desde la misma página.");
            y += 4;
            if (report::downloads()) {
                rd::circle(CX + 50, y + 15, 17, T.accent);
                ui::icon(UG_CHECK, CX + 50, y + 15, 22, T.on_accent);
                rd::text("Ya se descargó", CX + 84, y + 2, 21, T.accent, rd::Left, 0, true);
            } else rd::text("No cierres esta pantalla hasta descargarlo.", CX + 34, y + 2, 18, warn(), rd::Left, w);
            ui::panel(QX, TOP, QW, BOT - TOP, 24);
            rd::image(rep_qr, QX + 30, TOP + 30, QW - 60, QW - 60, 16);
            rd::text("O abre esta dirección:", QX + QW / 2, TOP + QW - 10, 17, T.sub, rd::Center, QW - 30);
            size_t s = rep_url.rfind('/');
            rd::text(rep_url.substr(7, s - 7), QX + QW / 2, TOP + QW + 16, 20, T.text, rd::Center, QW - 30, true);
            rd::text(rep_url.substr(s), QX + QW / 2, TOP + QW + 44, 20, T.text, rd::Center, QW - 30, true);
        } else {
            y += rd::text_wrap(rep_err + " Conéctala y crea el reporte otra vez, o saca el archivo de la SD.", CX + 32, y, 21, T.text, w, 30) + 14;
        }
        if (!rep->saved.empty()) {
            rd::text("También quedó en la SD:", CX + 34, BOT - 74, 16, T.sub);
            rd::text(rep->saved, CX + 34, BOT - 50, 16, T.sub, rd::Left, w);
        }
    }

    // ── Entrada ──
    Hints hints() override {
        if (job) return job->stop ? Hints{} : Hints{{"B", "Pausar"}};
        if (sec == Reports && rep) return {{"B", "Listo"}};
        if (!in_content && sec == Github) return {{"+", "Salir"}};
        if (!in_content) return {{"+", "Salir"}, {"A", sec == UpdateApp ? "Actualizar" : "Entrar"}};
        bool p;
        std::string l = sec == Versions ? version_button(p) : sec == Textures ? texture_button() : sec == Reports ? (rep_at < 8 ? "Elegir" : rep_at == 8 ? "Escribir" : "Crear") : "";
        Hints h{{"B", "Menú"}};
        if (sec == Versions && max_scroll > 1) h.push_back({"R", "Leer más"});
        if (!l.empty()) h.push_back({"A", l});
        return h;
    }
    int items() const { return new_app() ? 5 : 4; }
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
        if (sec == Github) people.load();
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
            if (sec != Github && ui::hit(in, x + 28, BOT - 28 - BH, w - 56, BH)) { in_content = true; press(); }
        }
    }
    void finish_job() {
        job->th.join();
        diet::Result r = job->res;
        job.reset();
        g.diet = diet::check(g.st.folder);
        if (r.rc < 0)
            app::dialog("No se pudo comprimir",
                        (g.diet == diet::Halfway ? "No abras el juego todavía: vuelve aquí para terminar. " : "") + r.err);
        else if (r.rc == 1) app::dialog("En pausa", "Puedes jugar. La próxima vez sigue donde quedó.");
        else if (!r.cut) app::toast(r.lights ? "Luz de " + std::to_string(r.lights) + " zonas aligerada" : std::string("Ya estaba todo comprimido"));
        else app::toast("De " + std::to_string(r.before >> 20) + " a " + std::to_string(r.after >> 20) + " MB");
    }

    // ── Dibujo ──
    void sidebar() {
        ui::panel(24, 24, 272, 672, 28);
        if (!logo) logo = decode(kLogo, sizeof(kLogo));
        rd::image(logo, 44, 46, 72, 72, 18);
        rd::text("GonDog", 132, 50, 28, T.text, rd::Left, 150, true);
        rd::text(std::string("v") + core::kVersion, 133, 86, 16, T.sub, rd::Left, 150);
        pill.step(item_y(sec), DT);
        rd::rect(36, pill.x, 248, 54, 16, rd::alpha(T.accent2, in_content ? 0.16f : 0.26f));
        const char* names[] = {"Versiones", "Texturas", "Reportar", "GitHub", "Actualizar app"};
        const int icons[] = {UG_GRID, UG_PHOTO, UG_NEWS, UG_USERS, UG_SPARK};
        for (int i = 0; i < items(); i++) {
            float y = item_y(i);
            ui::icon(icons[i], 68, y + 27, 28, i == sec ? T.accent : T.sub);
            rd::text(names[i], 98, y + 14, 20, T.text, rd::Left, 150, i == sec);
            if (i == Textures && !texture_button().empty()) rd::circle(264, y + 27, 5, warn());
        }
        rd::rect(48, 576, 224, 1, 0, T.line);
        rd::text("Instalada", 48, 592, 16, T.sub);
        rd::text(g.st.label.empty() ? "…" : g.st.label, 48, 612, 22, T.text, rd::Left, 224, true);
        if (g.st.edited || !g.st.pending.empty())
            rd::text(g.st.pending.empty() ? "Con ajustes propios" : "Cambio a medias", 48, 644, 15, warn(), rd::Left, 224);
    }
    void heading(const char* a, const std::string& b) {
        rd::text(a, CX, 34, 34, T.text, rd::Left, CW, true);
        rd::text(b, CX + 2, 78, 18, T.sub, rd::Left, CW);
    }
    void versions() {
        heading("Versiones", "Elige la que quieras y mira qué trae.");
        bool prim;
        std::string btn = version_button(prim);
        if (g.ver.empty()) {
            ui::panel(CX, TOP, CW, BOT - TOP, 24);
            rd::text(g.net_err.empty() ? "Buscando…" : "Sin versiones", CX + 40, TOP + 40, 26, T.text, rd::Left, 0, true);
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
            ui::panel(LX, y, LW, LH, 18, 1, i == ver);
            rd::text(v.name, LX + 20, y + 11, 21, T.text, rd::Left, LW - 70, true);
            rd::text(v.sub, LX + 20, y + 41, 16, v.rel.old ? warn() : T.sub, rd::Left, LW - 70);
            if (v.installed) {
                rd::circle(LX + LW - 32, y + LH / 2, 13, T.accent);
                ui::icon(UG_CHECK, LX + LW - 32, y + LH / 2, 18, T.on_accent);
            }
        }
        focus.to(LX, row_y(ver) - list_scroll, LW, LH, 18, DT);
        if (in_content) focus.draw();
        rd::clip_pop();

        const Version& v = g.ver[ver];
        ui::panel(DX, TOP, DW, BOT - TOP, 24);
        rd::text(v.name, DX + 32, TOP + 24, 30, T.text, rd::Left, DW - 220, true);
        rd::text(v.published ? v.rel.date : "Sin publicar", DX + DW - 32, TOP + 33, 17, T.sub, rd::Right);
        float top = TOP + 78, bot = BOT - 28 - BH - 18;
        rd::clip_push(DX, top, DW, bot - top);
        float y = top - scroll, y0 = y, w = DW - 64;
        if (v.rel.old) y += rd::text_wrap("Versión vieja: puede fallar.", DX + 32, y, 18, warn(), w, 26, rd::Left, true) + 8;
        for (auto& n : v.notes) {
            if (n.kind == 'h') y += rd::text_wrap(n.text, DX + 32, y + 6, 20, T.text, w, 28, rd::Left, true) + 12;
            else if (n.kind == '-') {
                rd::circle(DX + 39, y + 13, 3.5f, T.accent);
                y += rd::text_wrap(n.text, DX + 56, y, 18, T.text, w - 24, 26) + 7;
            } else y += rd::text_wrap(n.text, DX + 32, y, 18, T.sub, w, 26) + 10;
        }
        if (v.notes.empty() && !v.rel.old) rd::text("Sin notas.", DX + 32, y, 18, T.sub);
        max_scroll = std::max(0.f, y - y0 - (bot - top));
        rd::clip_pop();
        if (max_scroll > 1) {
            float h = bot - top, k = h * h / (h + max_scroll);
            rd::rect(DX + DW - 14, top + (h - k) * std::min(1.f, scroll / max_scroll), 4, k, 2, T.faint);
        }
        if (!btn.empty()) ui::button(DX + 28, BOT - 28 - BH, DW - 56, BH, btn, v.best ? UG_SPARK : UG_CHECK, prim);
        else {
            rd::text("Es la que tienes", DX + DW / 2, BOT - 28 - BH + 14, 19, T.accent, rd::Center, 0, true);
        }
    }
    void textures() {
        heading("Texturas", "Quita de la SD las partes que la Switch 1 nunca dibuja.");
        ui::panel(CX, TOP, CW, BOT - TOP, 24);
        float x = CX + 40, y = TOP + 36, w = CW - 80;
        if (job) {
            uint64_t t = job->total;
            float p = t ? std::min(1.f, (float)((double)job->done / t)) : 0;
            job->bar = ui::approach(job->bar, p, 10, DT);
            int s = (int)(app::time() - job->t0);
            char pc[16], tm[24];
            snprintf(pc, sizeof(pc), "%d %%", (int)(p * 100));
            snprintf(tm, sizeof(tm), "%d:%02d", s / 60, s % 60);
            rd::text(job->stop ? "Pausando…" : t ? "Comprimiendo" : "Leyendo el juego…", x, y, 30, T.text, rd::Left, 0, true);
            rd::text("No apagues la consola. Mejor si está cargando.", x, y + 48, 19, T.sub);
            rd::rect(x, y + 120, w, 16, 8, T.field);
            if (job->bar > 0.004f) rd::rect(x, y + 120, std::max(16.f, w * job->bar), 16, 8, T.accent);
            rd::text(pc, x, y + 154, 22, T.text, rd::Left, 0, true);
            rd::text(tm, x + w, y + 154, 22, T.sub, rd::Right);
            return;
        }
        const char *a = "…", *b = "";
        switch (g.diet) {
            case diet::Done: a = "Listas"; b = diet::found() ? "Ya las habías comprimido con otra herramienta. No hay que hacer nada." : "Ya tienes la compresión más nueva."; break;
            case diet::Ready: a = "Sin comprimir"; b = "Encontré texturas que todavía se pueden comprimir."; break;
            case diet::Outdated: a = "Hay una mejora"; b = "Esta app trae una compresión más nueva que la que aplicaste."; break;
            case diet::Halfway: a = "Falta terminar"; b = "Se cortó a la mitad. Termínala antes de abrir el juego."; break;
            case diet::NotNeeded: a = "No hace falta"; b = "Solo sirve con texture_size en 128 o 256. La versión recomendada ya viene así."; break;
            case diet::NoImage: a = "Imagen no encontrada"; b = "No encuentro romfs.o2n-image en la carpeta del juego."; break;
            default: break;
        }
        rd::text(a, x, y, 30, g.diet == diet::Done ? T.accent : T.text, rd::Left, w, true);
        rd::text(b, x, y + 48, 19, T.sub, rd::Left, w);
        const char* pts[] = {"El juego usa menos memoria.", "Las texturas se ven igual. La luz de los exteriores es un poco menos fina.", "Las mejoras llegan con la app: cuando haya una, aquí saldrá «Actualizar»."};
        for (int i = 0; i < 3; i++) {
            ui::icon(UG_CHECK, x + 12, y + 130 + i * 44, 24, T.accent);
            rd::text(pts[i], x + 40, y + 116 + i * 44, 20, T.text, rd::Left, w - 40);
        }
        std::string l = texture_button();
        if (l.empty()) return;
        ui::button(CX + 28, BOT - 28 - BH, CW - 56, BH, l, UG_SPARK, true);
        focus.to(CX + 28, BOT - 28 - BH, CW - 56, BH, BH / 2, DT);
        if (in_content) focus.draw();
    }
    void github() {
        heading("GitHub", "Quiénes lo hacen y dónde está el código.");
        const float W = 580, QX = CX + W + 20, QW = CW - W - 20;
        ui::panel(CX, TOP, W, BOT - TOP, 24);
        ui::panel(QX, TOP, QW, BOT - TOP, 24);
        if (!qr) qr = make_qr(core::kRepo);
        rd::image(qr, QX + 40, TOP + 40, QW - 80, QW - 80, 16);
        rd::text("Abrir en el celular", QX + QW / 2, TOP + QW - 18, 20, T.text, rd::Center, QW - 40, true);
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
            rd::text(team ? "Oot-GonDog" : "Ounce2NX, la base", CX + 32, y, 17, T.sub, rd::Left, 0, true);
            y += 32;
            for (auto& p : people.list) {
                if (p.who.team != (bool)team) continue;
                if (++shown > 6) { rest++; continue; }
                if (p.ready) { p.tex = decode(p.img.data(), p.img.size()); p.ready = false; core::Bytes().swap(p.img); }
                if (p.tex) rd::image(p.tex, CX + 32, y, 48, 48, 24);
                else { rd::circle(CX + 56, y + 24, 24, T.field); ui::icon(UG_USER, CX + 56, y + 24, 26, T.sub); }
                rd::text(p.who.login, CX + 96, y + 10, 21, T.text, rd::Left, 280, true);
                if (p.who.commits) rd::text(std::to_string(p.who.commits) + " cambios", CX + W - 32, y + 12, 17, T.sub, rd::Right);
                y += 60;
            }
            y += 10;
        }
        if (rest) rd::text("y " + std::to_string(rest) + " más", CX + 96, y - 4, 17, T.sub);
    }
    void draw(float) override {
        sidebar();
        if (sec == Textures) textures();
        else if (sec == Reports) reports();
        else if (sec == Github) github();
        else if (sec == UpdateApp) {
            heading("Actualizar app", "Hay una versión más nueva de GonDog. Se cierra y se vuelve a abrir sola.");
        } else versions();
    }
};
} // namespace

Screen* make_home_screen() { return new Home; }
