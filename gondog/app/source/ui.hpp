#include "language.hpp"
#pragma once
// Estilo visual de GonDog: tokens, animaciones y componentes (vidrio, botones, foco).
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "platform.hpp"
#include "render.hpp"

namespace ui {
using rd::Color;

struct Tokens {
    Color text, sub, faint, line, accent, accent2, on_accent, shadow, field;
};
extern Tokens T;
void init_tokens();
constexpr Color kGold = rd::hex(0xF7CD60), kLight = rd::hex(0xF3E2BB); // lo que va escrito sobre la madera
rd::Tex asset(const char* name); // imagen de romfs/tema (cacheada)
void bar(float x, float y, float w, float h, float alpha = 1); // la barra dorada de lo elegido

// Animación: se acerca al objetivo de forma suave e independiente de los FPS.
inline float approach(float cur, float target, float speed, float dt) {
    return cur + (target - cur) * (1.0f - expf(-speed * dt));
}
inline float ease_out(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return 1 - (1 - t) * (1 - t) * (1 - t); }

struct Spring {
    float x = 0, v = 0;
    void step(float target, float dt, float k = 260, float d = 30) {
        float a = -k * (x - target) - d * v;
        v += a * dt;
        x += v * dt;
    }
};

// Anillo de foco que se desliza de un elemento a otro.
struct Focus {
    Spring x, y, w, h, r;
    bool init = false;
    float glow = 0;
    void to(float X, float Y, float W, float H, float R, float dt);
    // Igual, pero para un elemento dibujado con escala s alrededor de su centro y desplazado dy.
    void to_scaled(float X, float Y, float W, float H, float R, float s, float dy, float dt) {
        to(X + W / 2 - W * s / 2, Y + dy + H / 2 - H * s / 2, W * s, H * s, R * s, dt);
    }
    void draw(float alpha = 1);
};

extern float g_time;

rd::Tex glyph(int id, bool filled = false); // textura del glifo (cacheada)
void icon(int id, float cx, float cy, float size, Color c, bool filled = false);

void panel(float x, float y, float w, float h, float r, float alpha = 1, bool strong = false);
void button(float x, float y, float w, float h, const std::string& label, int glyph_id, bool primary, float alpha = 1);
void chip(float x, float y, float w, float h, const std::string& label, bool selected);
void spinner(float cx, float cy, float r, Color c);
void btn_badge(float x, float y, const char* b, float size = 26); // círculo con la letra del botón
// Barra de ayudas abajo a la derecha: {"A",tr_ui("Aceptar", "OK")}...
void hints(const std::vector<std::pair<std::string, std::string>>& h, float alpha = 1);
float hints_width(const std::vector<std::pair<std::string, std::string>>& h);
bool hit(const Input& in, float x, float y, float w, float h);
} // namespace ui
