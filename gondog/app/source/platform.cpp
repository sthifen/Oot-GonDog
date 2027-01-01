#include "language.hpp"
#include <unistd.h>
#include "platform.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>

#ifdef __SWITCH__
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <switch.h>

#include <cstdio>
#include "core.hpp"
#include "gl.hpp"
#else
#include <SDL2/SDL.h>

#include "app.hpp"
#ifdef GD_PC
#include <algorithm>
#include <cmath>
#include "../pc/pantalla.hpp"
#include "../pc/pc.hpp"
#include "gl.hpp"
#include "logo.inc"
#include "stb_image.h"
#endif

#include <fstream>
#include <map>
#include <sstream>
#include <thread>
#include <vector>
#endif

namespace plat {
namespace {
// Autorrepetición y gestos táctiles comunes.
float g_hold[4] = {0};
bool g_was_touch = false;
float g_sx = 0, g_sy = 0, g_lx = 0, g_ly = 0;
bool g_moved = false;
float g_last = 0;

void finish_input(Input& in, bool touching, float tx, float ty) {
    float t = now();
    in.dt = std::fmin(0.05f, std::fmax(0.001f, t - g_last));
    g_last = t;
    const uint32_t dirs[4] = {B_UP, B_DOWN, B_LEFT, B_RIGHT};
    for (int i = 0; i < 4; i++) {
        if (in.down & dirs[i]) { in.rep |= dirs[i]; g_hold[i] = 0; }
        else if (in.held & dirs[i]) {
            g_hold[i] += in.dt;
            if (g_hold[i] > 0.38f) { in.rep |= dirs[i]; g_hold[i] -= 0.075f; }
        }
    }
    in.touching = touching;
    if (touching) { in.tx = tx; in.ty = ty; }
    else { in.tx = g_lx; in.ty = g_ly; }
    in.touch_start = touching && !g_was_touch;
    in.touch_end = !touching && g_was_touch;
    if (in.touch_start) { g_sx = tx; g_sy = ty; g_moved = false; }
    if (touching && (std::fabs(tx - g_sx) > 16 || std::fabs(ty - g_sy) > 16)) g_moved = true;
    in.sx = g_sx; in.sy = g_sy;
    in.dragging = touching && g_moved;
    in.tap = in.touch_end && !g_moved;
    g_was_touch = touching;
    if (touching) { g_lx = tx; g_ly = ty; }
}
} // namespace

#ifdef __SWITCH__
// ───────────── Consola ─────────────
namespace {
EGLDisplay g_dpy;
EGLContext g_ctx;
EGLSurface g_surf;
PadState g_pad;
PlFontData g_font;
u64 g_t0;
}

bool init(std::string& err) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();
    plInitialize(PlServiceType_User);
    plGetSharedFontByType(&g_font, PlSharedFontType_Standard);
    g_t0 = armGetSystemTick();

    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!g_dpy) { err = tr_ui("EGL: sin pantalla", "EGL display unavailable"); return false; }
    eglInitialize(g_dpy, nullptr, nullptr);
    eglBindAPI(EGL_OPENGL_API);
    EGLConfig cfg;
    EGLint n;
    const EGLint attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
                           EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_NONE};
    eglChooseConfig(g_dpy, attr, &cfg, 1, &n);
    if (n == 0) { err = tr_ui("EGL: sin configuración", "EGL configuration unavailable"); return false; }
    g_surf = eglCreateWindowSurface(g_dpy, cfg, nwindowGetDefault(), nullptr);
    const EGLint ctxattr[] = {EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR,
                              EGL_CONTEXT_MAJOR_VERSION_KHR, 4, EGL_CONTEXT_MINOR_VERSION_KHR, 3, EGL_NONE};
    g_ctx = eglCreateContext(g_dpy, cfg, EGL_NO_CONTEXT, ctxattr);
    if (!g_ctx) { err = tr_ui("EGL: sin contexto", "EGL context unavailable"); return false; }
    eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx);
    eglSwapInterval(g_dpy, 1);
    gladLoadGL();
    return true;
}

// Si la ventana de dibujo se pierde, la biblioteca gráfica llama a fatalThrow, y eso tumba la consola entera.
// El enlazador trae esas llamadas aquí (Makefile, --wrap): se anota el motivo y se cierra solo la app.
extern "C" void __wrap_fatalThrow(Result r) {
    char t[160];
    NWindow* w = nwindowGetDefault();
    snprintf(t, sizeof(t), "pantalla perdida: %04d-%04d, ventana %d, foco %d, modo %d", 2000 + R_MODULE(r), R_DESCRIPTION(r), w ? nwindowIsValid(w) : -1,
             (int)appletGetFocusState(), (int)appletGetOperationMode());
    core::trace(t);
    svcExitProcess();
    __builtin_unreachable();
}

static bool g_reboot = false;
void request_reboot() { g_reboot = true; }

void exit() {
    if (g_dpy) {
        eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_ctx) eglDestroyContext(g_dpy, g_ctx);
        if (g_surf) eglDestroySurface(g_dpy, g_surf);
        eglTerminate(g_dpy);
    }
    plExit();
    if (g_reboot && R_SUCCEEDED(spsmInitialize())) spsmShutdown(true); // reinicia la consola
}

bool loop() { return appletMainLoop(); }

Input poll() {
    Input in;
    padUpdate(&g_pad);
    u64 d = padGetButtonsDown(&g_pad), h = padGetButtons(&g_pad);
    auto map = [](u64 b) {
        uint32_t o = 0;
        if (b & HidNpadButton_A) o |= B_A;
        if (b & HidNpadButton_B) o |= B_B;
        if (b & HidNpadButton_X) o |= B_X;
        if (b & HidNpadButton_Y) o |= B_Y;
        if (b & HidNpadButton_L) o |= B_L;
        if (b & HidNpadButton_R) o |= B_R;
        if (b & HidNpadButton_ZL) o |= B_ZL;
        if (b & HidNpadButton_ZR) o |= B_ZR;
        if (b & HidNpadButton_Plus) o |= B_PLUS;
        if (b & HidNpadButton_Minus) o |= B_MINUS;
        if (b & (HidNpadButton_Up | HidNpadButton_StickLUp)) o |= B_UP;
        if (b & (HidNpadButton_Down | HidNpadButton_StickLDown)) o |= B_DOWN;
        if (b & (HidNpadButton_Left | HidNpadButton_StickLLeft)) o |= B_LEFT;
        if (b & (HidNpadButton_Right | HidNpadButton_StickLRight)) o |= B_RIGHT;
        return o;
    };
    in.down = map(d);
    in.held = map(h);
    HidAnalogStickState l = padGetStickPos(&g_pad, 0), r = padGetStickPos(&g_pad, 1);
    auto nrm = [](s32 v) {
        float f = v / 32767.0f;
        return std::fabs(f) < 0.15f ? 0.0f : f;
    };
    in.lx = nrm(l.x); in.ly = nrm(l.y); in.rx = nrm(r.x); in.ry = nrm(r.y);
    HidTouchScreenState ts = {0};
    hidGetTouchScreenStates(&ts, 1);
    finish_input(in, ts.count > 0, ts.count ? ts.touches[0].x : 0, ts.count ? ts.touches[0].y : 0);
    return in;
}

void swap() { eglSwapBuffers(g_dpy, g_surf); }
float now() { return armTicksToNs(armGetSystemTick() - g_t0) / 1e9f; }
bool is_applet() {
    AppletType t = appletGetAppletType();
    return t != AppletType_Application && t != AppletType_SystemApplication;
}
bool dark_theme() {
    ColorSetId cs = ColorSetId_Light;
    if (R_SUCCEEDED(setsysInitialize())) {
        setsysGetColorSetId(&cs);
        setsysExit();
    }
    return cs == ColorSetId_Dark;
}
const void* font_data(size_t& size) {
    size = g_font.size;
    return g_font.address;
}
bool keyboard(const std::string& header, const std::string& guide, const std::string& initial, std::string& out,
              int maxlen) {
    SwkbdConfig kbd;
    if (R_FAILED(swkbdCreate(&kbd, 0))) return false;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, header.c_str());
    swkbdConfigSetGuideText(&kbd, guide.c_str());
    swkbdConfigSetInitialText(&kbd, initial.c_str());
    swkbdConfigSetStringLenMax(&kbd, maxlen);
    char buf[512] = {0};
    Result rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_FAILED(rc)) return false;
    out = buf;
    return true;
}
void set_next_load(const std::string& nro, const std::string& args) { envSetNextLoad(nro.c_str(), args.c_str()); }
void sleep_ms(int ms) { svcSleepThread((s64)ms * 1000000); }
bool take_screenshot_request(std::string&) { return false; }

#else
// ───────────── PC (pruebas) ─────────────
namespace {
SDL_Window* g_win;
SDL_GLContext g_gl;
std::vector<char> g_fontbuf;
bool g_quit = false;
uint32_t g_keys_held = 0;
int g_frame = 0;
std::multimap<int, std::string> g_script; // fotograma -> acción
std::string g_shot;
uint32_t g_script_held = 0;
bool g_mouse = false;
float g_mx = 0, g_my = 0, g_wheel = 0;

uint32_t key_btn(SDL_Keycode k) {
    switch (k) {
        case SDLK_RETURN: case SDLK_a: return B_A;
        case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_b: return B_B;
        case SDLK_x: return B_X;
        case SDLK_y: return B_Y;
        case SDLK_q: return B_L;
        case SDLK_e: return B_R;
        case SDLK_1: return B_ZL;
        case SDLK_3: return B_ZR;
        case SDLK_PLUS: case SDLK_KP_PLUS: case SDLK_p: return B_PLUS;
        case SDLK_MINUS: case SDLK_KP_MINUS: case SDLK_m: return B_MINUS;
        case SDLK_UP: return B_UP;
        case SDLK_DOWN: return B_DOWN;
        case SDLK_LEFT: return B_LEFT;
        case SDLK_RIGHT: return B_RIGHT;
    }
    return 0;
}
uint32_t name_btn(const std::string& s) {
    static const std::map<std::string, uint32_t> m = {
        {"A", B_A}, {"B", B_B}, {"X", B_X}, {"Y", B_Y}, {"L", B_L}, {"R", B_R}, {"ZL", B_ZL}, {"ZR", B_ZR},
        {"PLUS", B_PLUS}, {"MINUS", B_MINUS}, {"UP", B_UP}, {"DOWN", B_DOWN}, {"LEFT", B_LEFT}, {"RIGHT", B_RIGHT}};
    auto it = m.find(s);
    return it == m.end() ? 0 : it->second;
}
} // namespace

#ifdef GD_PC
Vista vista;
static void mide() { // la pantalla de siempre, lo más grande que quepa en la ventana
    int w = W, h = H;
    SDL_GL_GetDrawableSize(g_win, &w, &h);
    vista.p = std::max(0.25f, std::min((float)w / W, (float)h / H));
    vista.w = (int)lroundf(W * vista.p);
    vista.h = (int)lroundf(H * vista.p);
    vista.x = (w - vista.w) / 2;
    vista.y = (h - vista.h) / 2;
}
static void raton(int x, int y) { // de la ventana a la pantalla de 1280x720
    int ww = W, wh = H, dw = W, dh = H;
    SDL_GetWindowSize(g_win, &ww, &wh);
    SDL_GL_GetDrawableSize(g_win, &dw, &dh);
    g_mx = ((float)x * dw / std::max(1, ww) - vista.x) / vista.p;
    g_my = ((float)y * dh / std::max(1, wh) - (dh - vista.h - vista.y)) / vista.p;
}
#endif
bool init(std::string& err) {
#ifdef GD_PC
    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "0");
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_setenv("SDL_VIDEO_X11_WMCLASS", "GonDog", 1);
    SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", "GonDog", 1);
#endif
    if (SDL_Init(SDL_INIT_VIDEO) < 0) { err = SDL_GetError(); return false; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#ifdef GD_PC
    int w = W, h = H;
    SDL_Rect u;
    if (!getenv("GONDOG_SCRIPT") && !SDL_GetDisplayUsableBounds(0, &u)) { // en pantallas grandes, ventana grande
        const float k = std::clamp(std::min(u.w * 0.85f / W, u.h * 0.85f / H), 0.6f, 2.0f);
        w = W * k; h = H * k;
    }
    g_win = SDL_CreateWindow("GonDog", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#else
    g_win = SDL_CreateWindow("GonDog (PC)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, SDL_WINDOW_OPENGL);
#endif
    if (!g_win) { err = SDL_GetError(); return false; }
    g_gl = SDL_GL_CreateContext(g_win);
    if (!g_gl) { err = SDL_GetError(); return false; }
    SDL_GL_SetSwapInterval(1);
#ifdef GD_PC
#ifdef _WIN32
    if (!gd_gl_carga()) { err = tr_ui("La tarjeta de video de esta PC no tiene OpenGL 3.3.", "This computer’s graphics card doesn’t support OpenGL 3.3."); return false; }
#endif
    SDL_SetWindowMinimumSize(g_win, 768, 432);
    mide();
    int iw, ih, ic;
    if (stbi_uc* px = stbi_load_from_memory(kLogo, sizeof(kLogo), &iw, &ih, &ic, 4)) {
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px, iw, ih, 32, iw * 4, SDL_PIXELFORMAT_RGBA32)) { SDL_SetWindowIcon(g_win, s); SDL_FreeSurface(s); }
        stbi_image_free(px);
    }
    { auto b = gdpc::recurso("tema/AlegreyaSans-Regular.ttf"); g_fontbuf.assign(b.begin(), b.end()); }
#else
    const char* fp = getenv("GONDOG_FONT");
    std::ifstream f(fp ? fp : "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf", std::ios::binary);
    g_fontbuf.assign(std::istreambuf_iterator<char>(f), {});
#endif
    if (g_fontbuf.empty()) { err = tr_ui("Sin fuente", "Could not load the font."); return false; }
    // Guion de pruebas: "20:DOWN;40:A;60:shot=a.png;80:quit"
    if (const char* sc = getenv("GONDOG_SCRIPT")) {
        std::stringstream ss(sc);
        std::string item;
        while (std::getline(ss, item, ';')) {
            size_t c = item.find(':');
            if (c != std::string::npos) g_script.insert({atoi(item.substr(0, c).c_str()), item.substr(c + 1)});
        }
    }
    return true;
}

void request_reboot() {}
void exit() {
    SDL_GL_DeleteContext(g_gl);
    SDL_DestroyWindow(g_win);
    SDL_Quit();
}

bool loop() { return !g_quit; }

Input poll() {
    Input in;
    uint32_t prev = g_keys_held | g_script_held;
    g_script_held = 0;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) g_quit = true;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) g_keys_held |= key_btn(e.key.keysym.sym);
        if (e.type == SDL_KEYUP) g_keys_held &= ~key_btn(e.key.keysym.sym);
#ifdef GD_PC
        if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED)) mide();
        if (e.type == SDL_DROPFILE) { std::string p = e.drop.file; for (auto& c : p) if (c == '\\') c = '/'; gdpc::pon_soltado(p); SDL_free(e.drop.file); }
        if (e.type == SDL_MOUSEWHEEL) g_wheel += e.wheel.y;
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button != SDL_BUTTON_LEFT) continue;
#endif
        if (e.type == SDL_MOUSEBUTTONDOWN) g_mouse = true;
        if (e.type == SDL_MOUSEBUTTONUP) g_mouse = false;
        if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) {
            int x, y;
            SDL_GetMouseState(&x, &y);
#ifdef GD_PC
            raton(x, y);
#else
            g_mx = x; g_my = y;
#endif
        }
    }
    auto range = g_script.equal_range(g_frame);
    for (auto it = range.first; it != range.second; ++it) {
        const std::string& a = it->second;
        if (a == "quit") g_quit = true;
        else if (a.rfind("shot=", 0) == 0) g_shot = a.substr(5);
        else if (a.rfind("tap=", 0) == 0) { /* tap=x,y */
            g_mx = atof(a.c_str() + 4); g_my = atof(strchr(a.c_str(), ',') + 1); g_mouse = !g_mouse;
        } else g_script_held |= name_btn(a);
    }
    if (!app::busy()) g_frame++; // el guion espera a que terminen las tareas
    in.held = g_keys_held | g_script_held;
    in.down = in.held & ~prev;
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    in.lx = (ks[SDL_SCANCODE_L] ? 1.f : 0.f) - (ks[SDL_SCANCODE_J] ? 1.f : 0.f);
    in.ly = (ks[SDL_SCANCODE_I] ? 1.f : 0.f) - (ks[SDL_SCANCODE_K] ? 1.f : 0.f);
    finish_input(in, g_mouse, g_mx, g_my);
    if (g_wheel) { in.wheel = g_wheel; g_wheel = 0; }
    return in;
}

void swap() { SDL_GL_SwapWindow(g_win); }
float now() {
    if (!g_script.empty()) return g_frame / 60.0f; // determinista en pruebas
    return SDL_GetTicks() / 1000.0f;
}
bool is_applet() { return false; }
bool dark_theme() { return getenv("GONDOG_DARK") != nullptr; }
const void* font_data(size_t& size) {
    size = g_fontbuf.size();
    return g_fontbuf.data();
}
bool keyboard(const std::string& header, const std::string& guide, const std::string& initial, std::string& out, int maxlen) {
#ifdef GD_PC
    g_keys_held = 0;
    return gdpc::teclado(header, guide, initial, out, maxlen);
#endif
    (void)guide; (void)maxlen;
    const char* k = getenv("GONDOG_KBD");
    out = k ? k : initial;
    printf(tr_ui("[teclado] %s -> %s\n", "[keyboard] %s -> %s\n"), header.c_str(), out.c_str());
    return true;
}
void set_next_load(const std::string& nro, const std::string& args) { printf(tr_ui("[abrir] %s %s\n", "[open] %s %s\n"), nro.c_str(), args.c_str()); }
void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
bool take_screenshot_request(std::string& path) {
    if (g_shot.empty()) return false;
    path = g_shot;
    g_shot.clear();
    return true;
}
#endif
} // namespace plat

namespace plat {
std::vector<uint8_t> asset(const std::string& name) {
#ifdef __SWITCH__
    std::string p = "romfs:/tema/" + name;
#elif defined(GD_PC)
    if (auto r = gdpc::recurso("tema/" + name); !r.empty()) return r;
    std::string p = name;
#else
    char e[4096];
    ssize_t n = readlink("/proc/self/exe", e, sizeof(e));
    std::string p(e, n > 0 ? n : 0);
    p = p.substr(0, p.rfind('/') + 1) + "../romfs/tema/" + name;
#endif
    std::vector<uint8_t> b;
    if (FILE* f = fopen(p.c_str(), "rb")) {
        fseek(f, 0, SEEK_END);
        b.resize(std::max(0l, ftell(f)));
        rewind(f);
        b.resize(fread(b.data(), 1, b.size(), f));
        fclose(f);
    }
    return b;
}
} // namespace plat
