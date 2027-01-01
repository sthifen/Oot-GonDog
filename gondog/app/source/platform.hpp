#pragma once
// Capa de plataforma: la misma app corre en la consola (libnx + EGL) y en la PC (SDL2) para probarla.
#include <cstdint>
#include <string>
#include <vector>

enum Btn : uint32_t {
    B_A = 1 << 0, B_B = 1 << 1, B_X = 1 << 2, B_Y = 1 << 3,
    B_L = 1 << 4, B_R = 1 << 5, B_ZL = 1 << 6, B_ZR = 1 << 7,
    B_PLUS = 1 << 8, B_MINUS = 1 << 9,
    B_UP = 1 << 10, B_DOWN = 1 << 11, B_LEFT = 1 << 12, B_RIGHT = 1 << 13,
};

struct Input {
    uint32_t down = 0, held = 0, rep = 0; // rep: direcciones con autorrepetición
    float lx = 0, ly = 0, rx = 0, ry = 0; // sticks (-1..1), y hacia arriba positivo
    bool touching = false, touch_start = false, touch_end = false, tap = false, dragging = false;
    float tx = 0, ty = 0, sx = 0, sy = 0; // posición actual / inicial del toque
    float dt = 1 / 60.0f;
    float wheel = 0; // rueda del ratón, en la PC
};

namespace plat {
constexpr int W = 1280, H = 720;
#ifdef GD_PC
struct Vista { int x = 0, y = 0, w = W, h = H; float p = 1; }; // dónde cae la pantalla de 1280x720 dentro de la ventana
extern Vista vista;
#endif
bool init(std::string& err);
void exit();
void request_reboot(); // al salir, reiniciar la consola
bool loop();                 // false cuando hay que salir
Input poll();
void swap();
float now();                 // segundos
bool is_applet();
bool dark_theme();
// Fuente normal del sistema (datos en memoria)
const void* font_data(size_t& size);
std::vector<uint8_t> asset(const std::string& name); // romfs/tema/<name>
bool keyboard(const std::string& header, const std::string& guide, const std::string& initial, std::string& out,
              int maxlen);
void set_next_load(const std::string& nro, const std::string& args); // al salir, abrir otro .nro
void sleep_ms(int ms);
bool take_screenshot_request(std::string& path); // solo PC (pruebas automáticas)
} // namespace plat
