#pragma once
// Renderer 2D con OpenGL: rectángulos redondeados con antialias, sombras suaves,
// vidrio esmerilado (blur del fondo), imágenes y texto.
#include <cstdint>
#include <string>

#include "img.hpp"

namespace rd {
struct Color {
    float r = 0, g = 0, b = 0, a = 1;
};
constexpr Color hex(uint32_t rgb, float a = 1) {
    return {((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, a};
}
inline Color alpha(Color c, float a) { return {c.r, c.g, c.b, c.a * a}; }
inline Color mix(Color a, Color b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

struct Tex {
    unsigned id = 0;
    int w = 0, h = 0;
    explicit operator bool() const { return id != 0; }
};
Tex upload_rgb(const Image& img);
Tex upload_rgba(int w, int h, const uint8_t* rgba);
void destroy(Tex& t);

bool init(std::string& err);
void shutdown();
void begin_frame();
void end_frame(); // también guarda capturas en la PC

// Capa de fondo: lo que se dibuje entre backdrop_begin/end se desenfoca para el vidrio.
void backdrop_begin();
void backdrop_end(float blur_strength = 1.0f);

void rect(float x, float y, float w, float h, float r, Color c);
void rect_grad(float x, float y, float w, float h, float r, Color top, Color bottom);
void stroke(float x, float y, float w, float h, float r, float width, Color c);
void shadow(float x, float y, float w, float h, float r, float blur, Color c, float dy = 0);
// Brillo solo por fuera del rectángulo.
void glow(float x, float y, float w, float h, float r, float blur, Color c);
void circle(float cx, float cy, float rad, Color c);
void ring(float cx, float cy, float rad, float width, Color c);
void line(float x0, float y0, float x1, float y1, float width, Color c);
// Imagen; cover=true recorta para llenar el rectángulo.
void image(const Tex& t, float x, float y, float w, float h, float r, float a = 1, bool cover = true);
void image_uv(const Tex& t, float x, float y, float w, float h, float r, float u0, float v0, float u1, float v1,
              float a = 1);
// Máscara (usa el alfa de la textura) pintada de un color: para íconos.
void mask(const Tex& t, float x, float y, float w, float h, Color c);
// Vidrio esmerilado: muestra el fondo desenfocado, teñido.
void glass(float x, float y, float w, float h, float r, Color tint, float a = 1);

enum Align { Left, Center, Right };
float text(const std::string& s, float x, float y, float size, Color c, Align al = Left, float max_w = 0,
           bool bold = false);
float text_w(const std::string& s, float size, bool bold = false);
float text_wrap(const std::string& s, float x, float y, float size, Color c, float max_w, float line_h = 0,
                Align al = Left, bool bold = false, int max_lines = 0);

void clip_push(float x, float y, float w, float h);
void clip_pop();
// Transformación: desplazamiento, escala alrededor de (ox,oy) y opacidad.
void push(float dx, float dy, float scale = 1, float alpha = 1, float ox = 0, float oy = 0);
void pop();
float cur_alpha();

// Leer los píxeles de un área (para exportar íconos dibujados con el renderer).
void read_rgba(int x, int y, int w, int h, uint8_t* out);
} // namespace rd
