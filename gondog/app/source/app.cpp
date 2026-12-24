#include "app.hpp"

#include <cmath>
#include <unistd.h>
#include <mutex>
#include <thread>

#include "core.hpp"
#include "icons.hpp"
#include "net.hpp"

#ifdef __SWITCH__
#include <switch.h>
#endif

Screen* make_home_screen(); // screens.cpp

namespace app {
namespace {
struct Entry {
    std::unique_ptr<Screen> s;
    float t = 0;
    bool closing = false;
};
std::vector<Entry> g_stack;
std::vector<std::function<void()>> g_pending;
bool g_quit = false;

struct Dialog {
    bool active = false, closing = false;
    float t = 0;
    std::string title, msg;
    std::vector<std::string> buttons;
    std::function<void(int)> cb;
    int sel = 0, primary = -1;
    ui::Focus focus;
} g_dlg;

struct Busy {
    bool active = false;
    float t = 0;
    std::string msg, next_msg; // next_msg: lo cambia el hilo de trabajo
    std::mutex mu;
    std::thread th;
    std::atomic<bool> done{false}, cancel{false}, can_cancel{false};
    std::function<void()> finish;
} g_busy;

std::string g_toast;
float g_toast_t = -10;
std::string g_self;
std::vector<uint8_t> g_new_self;
} // namespace

void push(Screen* s) {
    g_pending.push_back([s] { g_stack.push_back({std::unique_ptr<Screen>(s), 0, false}); });
}
void pop(int n) {
    g_pending.push_back([n] {
        int k = 0;
        for (int i = (int)g_stack.size() - 1; i >= 1 && k < n; i--)
            if (!g_stack[i].closing) { g_stack[i].closing = true; k++; }
    });
}
void pop_to_root() {
    g_pending.push_back([] {
        for (size_t i = 1; i < g_stack.size(); i++) g_stack[i].closing = true;
    });
}
void quit() { g_quit = true; }
bool quitting() { return g_quit; }
float time() { return ui::g_time; }

void dialog(const std::string& title, const std::string& msg, std::vector<std::string> buttons,
            std::function<void(int)> cb, int primary) {
    g_dlg.active = true;
    g_dlg.closing = false;
    g_dlg.t = 0;
    g_dlg.title = title;
    g_dlg.msg = msg;
    g_dlg.buttons = std::move(buttons);
    g_dlg.cb = std::move(cb);
    g_dlg.primary = primary < 0 ? (int)g_dlg.buttons.size() - 1 : primary;
    g_dlg.sel = g_dlg.primary;
    g_dlg.focus = ui::Focus();
}

void set_busy_msg(const std::string& msg) {
    std::lock_guard<std::mutex> lk(g_busy.mu);
    g_busy.next_msg = msg;
}

void run_busy(const std::string& msg, std::function<void(const std::atomic<bool>&)> work, std::function<void()> finish) {
    if (g_busy.th.joinable()) g_busy.th.join();
    g_busy.active = true;
    g_busy.msg = msg;
    g_busy.done = false;
    g_busy.cancel = false;
    g_busy.can_cancel = false;
    g_busy.finish = std::move(finish);
    g_busy.th = std::thread([work] {
        work(g_busy.cancel);
        g_busy.done = true;
    });
}
bool busy() { return g_busy.active; }
void set_cancelable(bool on) { g_busy.can_cancel = on; }
const std::string& self_path() { return g_self; }
void replace_self(std::vector<uint8_t> nro) {
    g_new_self = std::move(nro);
    quit();
}
void toast(const std::string& s) {
    g_toast = s;
    g_toast_t = ui::g_time;
}


void draw_aurora() {
    using rd::hex;
    float t = ui::g_time * 0.15f;
    bool dk = ui::T.dark;
    rd::rect_grad(0, 0, plat::W, plat::H, 0, dk ? hex(0x0B1220) : hex(0xEEF2FF), dk ? hex(0x111827) : hex(0xF0FDFA));
    struct B {
        uint32_t c;
        float x, y, r, sx, sy, ph;
    };
    static const B blobs[] = {
        {0x34D399, 0.22f, 0.30f, 360, 0.9f, 0.7f, 0.0f}, {0xFBBF24, 0.78f, 0.25f, 340, 0.7f, 1.1f, 1.7f},
        {0x10B981, 0.65f, 0.85f, 380, 1.2f, 0.8f, 3.1f}, {0x2DD4BF, 0.15f, 0.90f, 300, 0.8f, 1.3f, 4.4f},
    };
    for (auto& b : blobs) {
        float cx = (b.x + 0.08f * sinf(t * b.sx + b.ph)) * plat::W;
        float cy = (b.y + 0.08f * cosf(t * b.sy + b.ph)) * plat::H;
        rd::shadow(cx - b.r / 2, cy - b.r / 2, b.r, b.r, b.r / 2, b.r * 0.6f, hex(b.c, dk ? 0.55f : 0.65f));
    }
}

// ───────── Superposiciones ─────────
static void update_dialog(const Input& in) {
    int nb = g_dlg.buttons.size();
    if (in.rep & B_LEFT) g_dlg.sel = std::max(0, g_dlg.sel - 1);
    if (in.rep & B_RIGHT) g_dlg.sel = std::min(nb - 1, g_dlg.sel + 1);
    int pick = -1;
    if (in.down & B_A) pick = g_dlg.sel;
    if (in.down & B_B) pick = nb == 1 ? 0 : -2;
    if (in.tap) {
        // Las coordenadas de los botones se calculan igual que al dibujar.
        float w = 700, bh = 56, gap = 14;
        float bw = (w - 64 - gap * (nb - 1)) / nb;
        float th = rd::text_wrap(g_dlg.msg, -9999, -9999, 21, ui::T.sub, w - 80) + 0;
        float h = 96 + th + 40 + bh + 32;
        float x = (plat::W - w) / 2, y = (plat::H - h) / 2;
        for (int i = 0; i < nb; i++)
            if (ui::hit(in, x + 32 + i * (bw + gap), y + h - 32 - bh, bw, bh)) pick = i;
    }
    if (pick != -1) {
        g_dlg.closing = true;
        auto cb = g_dlg.cb;
        g_dlg.cb = nullptr;
        if (cb && pick >= 0) cb(pick);
    }
}

static void draw_dialog(float dt) {
    g_dlg.t = ui::approach(g_dlg.t, g_dlg.closing ? 0 : 1, 14, dt);
    if (g_dlg.closing && g_dlg.t < 0.02f) { g_dlg.active = false; return; }
    float a = ui::ease_out(g_dlg.t);
    rd::rect(0, 0, plat::W, plat::H, 0, rd::hex(0x000000, 0.32f * a));
    int nb = g_dlg.buttons.size();
    float w = 700, bh = 56, gap = 14;
    float th = rd::text_wrap(g_dlg.msg, -9999, -9999, 21, ui::T.sub, w - 80);
    float h = 96 + th + 40 + bh + 32;
    float x = (plat::W - w) / 2, y = (plat::H - h) / 2;
    rd::push(0, 0, 0.92f + 0.08f * a, a, plat::W / 2.0f, plat::H / 2.0f);
    ui::panel(x, y, w, h, 28, 1, true);
    rd::text(g_dlg.title, plat::W / 2.0f, y + 34, 28, ui::T.text, rd::Center, w - 60, true);
    rd::text_wrap(g_dlg.msg, plat::W / 2.0f, y + 88, 21, ui::T.sub, w - 80, 0, rd::Center);
    float bw = (w - 64 - gap * (nb - 1)) / nb;
    float by = y + h - 32 - bh;
    for (int i = 0; i < nb; i++) {
        float bx = x + 32 + i * (bw + gap);
        ui::button(bx, by, bw, bh, g_dlg.buttons[i], -1, i == g_dlg.primary);
        if (i == g_dlg.sel) g_dlg.focus.to(bx, by, bw, bh, bh / 2, dt);
    }
    g_dlg.focus.draw();
    rd::pop();
}

static void draw_busy(float dt) {
    g_busy.t = ui::approach(g_busy.t, g_busy.active ? 1 : 0, 14, dt);
    if (g_busy.t < 0.01f) return;
    float a = ui::ease_out(g_busy.t);
    rd::rect(0, 0, plat::W, plat::H, 0, rd::hex(0x000000, 0.25f * a));
    {
        std::lock_guard<std::mutex> lk(g_busy.mu);
        if (!g_busy.next_msg.empty()) g_busy.msg = std::move(g_busy.next_msg), g_busy.next_msg.clear();
    }
    float tw = std::min(620.f, rd::text_w(g_busy.msg, 22));
    float w = tw + 130, h = 84;
    float x = (plat::W - w) / 2, y = (plat::H - h) / 2;
    rd::push(0, 0, 0.94f + 0.06f * a, a, plat::W / 2.0f, plat::H / 2.0f);
    ui::panel(x, y, w, h, 42, 1, true);
    ui::spinner(x + 46, y + h / 2, 14, ui::T.accent);
    bool can = g_busy.can_cancel;
    rd::text(g_busy.msg, x + 82, y + (can ? 18 : 28), 22, ui::T.text, rd::Left, 620);
    if (can) rd::text("B para cancelar", x + 82, y + 48, 15, ui::T.sub);
    rd::pop();
}

static void draw_toast() {
    float age = ui::g_time - g_toast_t;
    if (age > 3.0f) return;
    float a = age < 0.25f ? ui::ease_out(age / 0.25f) : age > 2.6f ? 1 - (age - 2.6f) / 0.4f : 1;
    float tw = rd::text_w(g_toast, 20);
    float w = tw + 84, h = 52, x = (plat::W - w) / 2, y = plat::H - 210 + (1 - a) * 20;
    rd::push(0, 0, 1, a);
    ui::panel(x, y, w, h, 26, 1, true);
    rd::circle(x + 30, y + h / 2, 13, ui::T.accent);
    ui::icon(UG_CHECK, x + 30, y + h / 2, 18, ui::T.on_accent);
    rd::text(g_toast, x + 54, y + 13, 20, ui::T.text);
    rd::pop();
}
} // namespace app

int main(int argc, char** argv) {
    using namespace app;
    if (argc > 0 && argv[0] && !std::string(argv[0]).compare(0, 6, "sdmc:/")) g_self = argv[0];
#ifdef __SWITCH__
    romfsInit();
#endif
    core::trace("abrir pantalla");
    std::string err;
    if (!plat::init(err)) {
        fprintf(stderr, "init: %s\n", err.c_str());
        return 1;
    }
    core::trace("abrir red");
    net_init();
    core::trace("preparar dibujo");
    if (!rd::init(err)) {
        fprintf(stderr, "render: %s\n", err.c_str());
        return 1;
    }
    ui::init_tokens(plat::dark_theme());
    core::trace("menu");
    g_stack.push_back({std::unique_ptr<Screen>(make_home_screen()), 1, false});

    while (plat::loop() && !g_quit) {
        Input in = plat::poll();
        ui::g_time = plat::now();
        float dt = in.dt;

        // Entrada: tarea > diálogo > pantalla superior.
        if (g_busy.active) {
            if ((in.down & B_B) && g_busy.can_cancel) g_busy.cancel = true;
            if (g_busy.done) {
                g_busy.th.join();
                g_busy.active = false;
                auto fin = std::move(g_busy.finish);
                g_busy.finish = nullptr;
                if (fin) fin();
            }
        } else if (g_dlg.active && !g_dlg.closing) {
            update_dialog(in);
        } else if (!g_stack.empty() && !g_stack.back().closing) {
            g_stack.back().s->update(in);
        }
        for (auto& f : g_pending) f();
        g_pending.clear();

        // Transiciones
        for (auto& e : g_stack) e.t = ui::approach(e.t, e.closing ? 0 : 1, 12, dt);
        while (g_stack.size() > 1 && g_stack.back().closing && g_stack.back().t < 0.02f) g_stack.pop_back();
        // También quita pantallas cerradas que quedaron debajo (pop múltiple).
        for (size_t i = 1; i + 1 < g_stack.size();)
            if (g_stack[i].closing && g_stack[i].t < 0.02f) g_stack.erase(g_stack.begin() + i);
            else i++;
        if (g_stack.empty()) break;

        rd::begin_frame();
        // Pantalla de frente: la última no modal. Debajo se ve la anterior mientras dura la transición.
        int front = (int)g_stack.size() - 1;
        while (front > 0 && g_stack[front].s->modal()) front--;
        int base = front;
        if (base > 0 && g_stack[front].t < 0.98f) {
            base--;
            while (base > 0 && g_stack[base].s->modal()) base--;
        }
        // Fondo desenfocado: el de la pantalla más alta que lo dibuje.
        rd::backdrop_begin();
        bool drew = false;
        for (int i = front; i >= 0 && !drew; i--)
            if (!g_stack[i].s->modal()) drew = g_stack[i].s->draw_backdrop();
        if (!drew) draw_aurora();
        rd::backdrop_end();

        float fa = ui::ease_out(g_stack[front].t);
        for (int i = base; i < (int)g_stack.size(); i++) {
            Entry& e = g_stack[i];
            float a = ui::ease_out(e.t);
            if (e.s->modal()) {
                if (i < front) continue;
                e.s->draw(a);
            } else if (i < front) {
                // La de atrás se desvanece y se corre un poco a la izquierda.
                rd::push(-fa * 36, 0, 1, 1 - fa);
                e.s->draw(1);
                rd::pop();
            } else {
                rd::push((1 - a) * 48, 0, 0.985f + 0.015f * a, a, plat::W / 2.0f, plat::H / 2.0f);
                e.s->draw(a);
                rd::pop();
            }
        }
        Entry& top = g_stack.back();
        if (!g_busy.active && !(g_dlg.active && !g_dlg.closing)) ui::hints(top.s->hints(), ui::ease_out(top.t));
        if (g_dlg.active) draw_dialog(dt);
        draw_busy(dt);
        draw_toast();
        rd::end_frame();
    }

    if (g_busy.th.joinable()) {
        g_busy.cancel = true;
        g_busy.th.join();
    }
    g_stack.clear();
    core::trace("salir");
    rd::shutdown();
    bool stuck = net_stuck();
    if (!stuck) net_exit();
    plat::exit();
#ifdef __SWITCH__
    romfsExit(); // suelta el .nro antes de cambiarlo
#endif
    if (!g_new_self.empty() && core::write_file(g_self, g_new_self)) plat::set_next_load(g_self, "\"" + g_self + "\"");
#ifdef __SWITCH__
    if (stuck) svcExitProcess(); // con un hilo atascado no se puede volver al menú homebrew
#else
    if (stuck) _exit(0);
#endif
    return 0;
}
