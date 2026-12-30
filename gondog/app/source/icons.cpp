#include "language.hpp"
#include "icons.hpp"

#include <algorithm>
#include <cmath>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

const IconSlot kIconSlots[] = {
    {"album", tr_ui("Álbum", "Album"), 64, 56},      {"news", tr_ui("Noticias", "News"), 64, 56},     {"shop", tr_ui("Tienda", "Nintendo eShop"), 64, 56},
    {"controller", tr_ui("Mandos", "Controllers"), 64, 56}, {"settings", tr_ui("Configuración", "Settings"), 64, 56}, {"power", tr_ui("Apagar", "Power options"), 64, 56},
    {"nso", tr_ui("En línea", "Nintendo Switch Online"), 64, 56},     {"card", tr_ui("Tarjeta de juego", "Game card"), 64, 56}, {"share", tr_ui("Compartir", "Share"), 64, 56},
    {"lock", tr_ui("Bloqueo (inicio)", "Lock screen"), 184, 168},
};
const int kIconSlotCount = sizeof(kIconSlots) / sizeof(kIconSlots[0]);

const char* kIconStyleNames[] = {"Original", tr_ui("Línea", "Outline"), tr_ui("Relleno", "Filled"), tr_ui("Burbuja", "Bubble")};

const IconColor kIconColors[] = {
    {tr_ui("Blanco", "White"), 0xFFFFFF, 0xF1F1F1},    {tr_ui("Grafito", "Graphite"), 0x3A3A3C, 0x1C1C1E},  {tr_ui("Turquesa", "Turquoise"), 0x5EEAD4, 0x0F766E},
    {tr_ui("Cielo", "Sky"), 0x7DD3FC, 0x2563EB},     {tr_ui("Lila", "Lilac"), 0xD8B4FE, 0x7C3AED},     {tr_ui("Rosa", "Pink"), 0xF9A8D4, 0xDB2777},
    {tr_ui("Atardecer", "Sunset"), 0xFDBA74, 0xE11D48}, {tr_ui("Menta", "Mint"), 0xA7F3D0, 0x059669},    {tr_ui("Oro", "Gold"), 0xFDE68A, 0xD97706},
};
const int kIconColorCount = sizeof(kIconColors) / sizeof(kIconColors[0]);

namespace {
struct V {
    float x, y;
};
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y}; }
inline float len(V a) { return sqrtf(a.x * a.x + a.y * a.y); }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y; }

float circle(V p, V c, float r) { return len(p - c) - r; }
float ring(V p, V c, float r, float t) { return fabsf(len(p - c) - r) - t / 2; }
float box(V p, V c, V hs, float r) {
    V q = {fabsf(p.x - c.x) - hs.x + r, fabsf(p.y - c.y) - hs.y + r};
    V m = {std::max(q.x, 0.f), std::max(q.y, 0.f)};
    return len(m) + std::min(std::max(q.x, q.y), 0.f) - r;
}
float outline(float d, float t) { return fabsf(d) - t / 2; }
float seg(V p, V a, V b, float t) {
    V pa = p - a, ba = b - a;
    float h = std::clamp(dot(pa, ba) / dot(ba, ba), 0.f, 1.f);
    return len({pa.x - ba.x * h, pa.y - ba.y * h}) - t / 2;
}
float tri(V p, V a, V b, V c) {
    // Distancia con signo a un triángulo (Inigo Quilez).
    V e0 = b - a, e1 = c - b, e2 = a - c;
    V v0 = p - a, v1 = p - b, v2 = p - c;
    auto cl = [](V v, V e) {
        float h = std::clamp(dot(v, e) / dot(e, e), 0.f, 1.f);
        return V{v.x - e.x * h, v.y - e.y * h};
    };
    V pq0 = cl(v0, e0), pq1 = cl(v1, e1), pq2 = cl(v2, e2);
    float s = (e0.x * e2.y - e0.y * e2.x) > 0 ? 1.f : -1.f;
    float d0 = dot(pq0, pq0), d1 = dot(pq1, pq1), d2 = dot(pq2, pq2);
    float s0 = s * (v0.x * e0.y - v0.y * e0.x), s1 = s * (v1.x * e1.y - v1.y * e1.x), s2 = s * (v2.x * e2.y - v2.y * e2.x);
    float d = std::min({d0, d1, d2});
    float sg = std::min({s0, s1, s2});
    return -sqrtf(d) * (sg > 0 ? 1.f : (sg < 0 ? -1.f : 0.f));
}
inline float U(float a, float b) { return std::min(a, b); }
inline float S(float a, float b) { return std::max(a, -b); } // a menos b

float gear(V p) {
    float d = circle(p, {0, 0}, 0.6f);
    for (int k = 0; k < 8; k++) {
        float a = k * 3.14159265f / 4;
        float c = cosf(a), s = sinf(a);
        V q = {p.x * c + p.y * s, -p.x * s + p.y * c};
        d = U(d, box(q, {0.72f, 0}, {0.2f, 0.15f}, 0.06f));
    }
    return d;
}

// Distancia del glifo. filled=true: versión rellena (con recortes); si no, contorno de grosor t.
float glyph(int slot, V p, bool filled, float t) {
    switch (slot) {
        case 0: { // álbum: foto
            float frame = box(p, {0, 0}, {0.85f, 0.66f}, 0.16f);
            float mount = tri(p, {-0.6f, 0.46f}, {-0.12f, -0.12f}, {0.36f, 0.46f});
            mount = U(mount, tri(p, {0.12f, 0.46f}, {0.38f, 0.12f}, {0.64f, 0.46f}));
            float sun = circle(p, {0.38f, -0.26f}, 0.13f);
            if (filled) return S(frame, U(mount, sun) - 0.02f);
            return U(outline(frame, t), U(mount, sun));
        }
        case 1: { // noticias: hoja con líneas
            float page = box(p, {0, 0}, {0.72f, 0.86f}, 0.14f);
            float ln = U(seg(p, {-0.38f, -0.4f}, {0.38f, -0.4f}, t), U(seg(p, {-0.38f, 0}, {0.38f, 0}, t),
                                                                          seg(p, {-0.38f, 0.4f}, {0.12f, 0.4f}, t)));
            if (filled) return S(page, ln);
            return U(outline(page, t), ln);
        }
        case 2: { // tienda: bolsa
            float body = box(p, {0, 0.2f}, {0.74f, 0.62f}, 0.14f);
            float handle = std::max(ring(p, {0, -0.38f}, 0.32f, t), p.y + 0.38f - 0.05f);
            if (filled) return U(body, handle);
            return U(outline(body, t), handle);
        }
        case 3: { // mandos: control genérico
            float body = box(p, {0, 0.05f}, {0.92f, 0.5f}, 0.42f);
            float dpad = U(seg(p, {-0.62f, 0.05f}, {-0.26f, 0.05f}, t * 0.9f), seg(p, {-0.44f, -0.13f}, {-0.44f, 0.23f}, t * 0.9f));
            float bt = U(circle(p, {0.34f, -0.06f}, 0.1f), circle(p, {0.56f, 0.16f}, 0.1f));
            if (filled) return S(body, U(dpad, bt));
            return U(outline(body, t), U(dpad, bt));
        }
        case 4: { // configuración: engranaje
            float g = gear(p);
            float hole = circle(p, {0, 0}, 0.26f);
            if (filled) return S(g, hole);
            return U(outline(g, t), outline(hole, t));
        }
        case 5: { // apagar
            float tt = filled ? t * 1.5f : t;
            float r = ring(p, {0, 0.06f}, 0.66f, tt);
            float gap = box(p, {0, -0.55f}, {0.26f, 0.4f}, 0);
            return U(S(r, gap), seg(p, {0, -0.88f}, {0, -0.06f}, tt));
        }
        case 6: { // en línea: globo
            float g = circle(p, {0, 0}, 0.82f);
            V q = {p.x * 2.1f, p.y};
            float mer = ring(q, {0, 0}, 0.82f, t * 2.1f) / 2.1f;
            float eq = seg(p, {-0.82f, 0}, {0.82f, 0}, t);
            float lines = U(mer, eq);
            if (filled) return S(g, lines);
            return U(outline(g, t), lines);
        }
        case 7: { // tarjeta de juego
            float card = S(box(p, {0, 0}, {0.62f, 0.86f}, 0.12f), tri(p, {0.2f, -0.9f}, {0.7f, -0.9f}, {0.7f, -0.4f}));
            float label = box(p, {0, 0.22f}, {0.36f, 0.34f}, 0.06f);
            if (filled) return S(card, label);
            return U(outline(card, t), label);
        }
        case 8: { // compartir
            V a = {0.52f, -0.56f}, b = {-0.52f, 0}, c = {0.52f, 0.56f};
            float links = U(seg(p, a, b, t), seg(p, b, c, t));
            float r = 0.22f;
            if (filled) return U(links, U(circle(p, a, r), U(circle(p, b, r), circle(p, c, r))));
            return U(links, U(ring(p, a, r, t), U(ring(p, b, r, t), ring(p, c, r, t))));
        }
        case 9: { // bloqueo: casita
            float roof = tri(p, {-0.9f, -0.02f}, {0, -0.86f}, {0.9f, -0.02f});
            float body = box(p, {0, 0.38f}, {0.62f, 0.46f}, 0.1f);
            float house = U(roof, body);
            float door = box(p, {0, 0.56f}, {0.17f, 0.28f}, 0.08f);
            if (filled) return S(house, door);
            return U(outline(house, t), outline(door, t));
        }
        // ── Glifos de la interfaz de GonDog ──
        case 20: { // candado
            float body = box(p, {0, 0.3f}, {0.62f, 0.5f}, 0.14f);
            float arc = std::max(ring(p, {0, -0.2f}, 0.36f, t), p.y + 0.2f);
            arc = U(arc, U(seg(p, {-0.36f, -0.2f}, {-0.36f, -0.05f}, t), seg(p, {0.36f, -0.2f}, {0.36f, -0.05f}, t)));
            if (filled) return U(body, arc);
            return U(outline(body, t), arc);
        }
        case 21: { // cuadrícula
            float d = 1e9f;
            for (int i = 0; i < 4; i++) {
                V c = {(i % 2) ? 0.42f : -0.42f, (i / 2) ? 0.42f : -0.42f};
                float b = box(p, c, {0.32f, 0.32f}, 0.1f);
                d = U(d, filled ? b : outline(b, t));
            }
            return d;
        }
        case 22: { // usuario
            float head = circle(p, {0, -0.38f}, 0.32f);
            float body = std::max(circle(p, {0, 0.9f}, 0.72f), p.y - 0.75f);
            if (filled) return U(head, body);
            return U(outline(head, t), outline(body, t));
        }
        case 23: { // usuarios
            float a = U(circle(p, {-0.32f, -0.3f}, 0.24f), std::max(circle(p, {-0.32f, 0.72f}, 0.5f), p.y - 0.62f));
            float b = U(circle(p, {0.38f, -0.18f}, 0.2f), std::max(circle(p, {0.38f, 0.74f}, 0.44f), p.y - 0.62f));
            if (filled) return U(a, b);
            return U(outline(a, t), outline(b, t));
        }
        case 24: // lupa
            return U(ring(p, {-0.15f, -0.15f}, 0.52f, t), seg(p, {0.24f, 0.24f}, {0.72f, 0.72f}, t * 1.3f));
        case 25: { // enlace
            V q = {(p.x + p.y) * 0.7071f, (p.y - p.x) * 0.7071f};
            return U(outline(box(q, {-0.38f, 0}, {0.42f, 0.22f}, 0.22f), t), outline(box(q, {0.38f, 0}, {0.42f, 0.22f}, 0.22f), t));
        }
        case 26: { // teléfono
            float b = box(p, {0, 0}, {0.42f, 0.78f}, 0.14f);
            return U(outline(b, t), seg(p, {-0.1f, 0.56f}, {0.1f, 0.56f}, t));
        }
        case 27: // más
            return U(seg(p, {-0.62f, 0}, {0.62f, 0}, t * 1.2f), seg(p, {0, -0.62f}, {0, 0.62f}, t * 1.2f));
        case 28: { // papelera
            float b = box(p, {0, 0.2f}, {0.5f, 0.6f}, 0.1f);
            float lid = U(seg(p, {-0.68f, -0.52f}, {0.68f, -0.52f}, t), seg(p, {-0.2f, -0.74f}, {0.2f, -0.74f}, t));
            return U(outline(b, t), U(lid, U(seg(p, {-0.18f, 0}, {-0.18f, 0.48f}, t * 0.8f), seg(p, {0.18f, 0}, {0.18f, 0.48f}, t * 0.8f))));
        }
        case 29: // recorte
            return U(U(seg(p, {-0.45f, -0.8f}, {-0.45f, 0.45f}, t), seg(p, {-0.45f, 0.45f}, {0.8f, 0.45f}, t)),
                     U(seg(p, {-0.8f, -0.45f}, {0.45f, -0.45f}, t), seg(p, {0.45f, -0.45f}, {0.45f, 0.8f}, t)));
        case 30: { // paleta
            float pal = S(circle(p, {0, 0}, 0.82f), circle(p, {0.42f, 0.42f}, 0.26f));
            float holes = U(U(circle(p, {-0.36f, -0.2f}, 0.13f), circle(p, {0.05f, -0.45f}, 0.13f)), circle(p, {-0.3f, 0.3f}, 0.13f));
            if (filled) return S(pal, holes);
            return U(outline(pal, t), holes);
        }
        case 31: // check
            return U(seg(p, {-0.62f, 0.02f}, {-0.18f, 0.46f}, t * 1.3f), seg(p, {-0.18f, 0.46f}, {0.66f, -0.42f}, t * 1.3f));
        case 32: { // destello (aplicar)
            float d = 1e9f;
            for (int i = 0; i < 4; i++) {
                float a = i * 1.5707963f;
                V tip = {cosf(a) * 0.86f, sinf(a) * 0.86f};
                V l = {cosf(a + 1.5707963f) * 0.18f, sinf(a + 1.5707963f) * 0.18f};
                d = U(d, tri(p, {l.x, l.y}, tip, {-l.x, -l.y}));
            }
            return U(d, circle(p, {0, 0}, 0.2f));
        }
        case 33: // flecha atrás
            return U(seg(p, {-0.6f, 0}, {0.6f, 0}, t * 1.2f), U(seg(p, {-0.6f, 0}, {-0.1f, -0.5f}, t * 1.2f), seg(p, {-0.6f, 0}, {-0.1f, 0.5f}, t * 1.2f)));
        case 34: { // carpeta
            float b = U(box(p, {0, 0.12f}, {0.82f, 0.58f}, 0.12f), box(p, {-0.42f, -0.5f}, {0.4f, 0.16f}, 0.08f));
            if (filled) return b;
            return outline(b, t);
        }
    }
    return 1e9f;
}

struct C3 {
    float r, g, b;
};
C3 rgb(uint32_t c) { return {((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f}; }
} // namespace

std::vector<uint8_t> draw_icon(int slot, IconStyle style, int color, int w, int h) {
    std::vector<uint8_t> out((size_t)w * h * 4, 0);
    if (style == IS_ORIGINAL) return out;
    const IconColor& col = kIconColors[std::clamp(color, 0, kIconColorCount - 1)];
    C3 ca = rgb(col.a), cb = rgb(col.b);
    float side = std::min(w, h);
    float half = side * 0.5f;
    float scale = (style == IS_BURBUJA) ? 0.56f : 0.82f; // tamaño del glifo dentro del área
    float px = 1.0f / (half * scale);                     // una unidad de píxel en coordenadas del glifo
    float t = 0.16f;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            V p = {(x + 0.5f - w / 2.0f) / (half * scale), (y + 0.5f - h / 2.0f) / (half * scale)};
            float gy = (y + 0.5f) / h;
            C3 grad = {ca.r + (cb.r - ca.r) * gy, ca.g + (cb.g - ca.g) * gy, ca.b + (cb.b - ca.b) * gy};
            float r = 0, g = 0, b = 0, a = 0;
            if (style == IS_BURBUJA) {
                V q = {(x + 0.5f - w / 2.0f) / half, (y + 0.5f - h / 2.0f) / half};
                float db = (len(q) - 0.96f) * half;
                float cov_b = std::clamp(0.5f - db, 0.f, 1.f);
                float dg = glyph(slot, p, false, t) / px;
                float cov_g = std::clamp(0.5f - dg, 0.f, 1.f) * cov_b;
                bool light = col.a == 0xFFFFFF;
                C3 gc = light ? C3{0.15f, 0.15f, 0.16f} : C3{1, 1, 1};
                r = grad.r * (1 - cov_g) + gc.r * cov_g;
                g = grad.g * (1 - cov_g) + gc.g * cov_g;
                b = grad.b * (1 - cov_g) + gc.b * cov_g;
                a = cov_b;
            } else {
                float d = glyph(slot, p, style == IS_RELLENO, t) / px;
                a = std::clamp(0.5f - d, 0.f, 1.f);
                r = grad.r; g = grad.g; b = grad.b;
            }
            uint8_t* o = &out[((size_t)y * w + x) * 4];
            o[0] = (uint8_t)(r * 255 + 0.5f);
            o[1] = (uint8_t)(g * 255 + 0.5f);
            o[2] = (uint8_t)(b * 255 + 0.5f);
            o[3] = (uint8_t)(a * 255 + 0.5f);
        }
    return out;
}

std::vector<uint8_t> draw_glyph_mask(int id, int size, bool filled) {
    std::vector<uint8_t> out((size_t)size * size * 4, 255);
    float half = size * 0.5f, scale = 0.84f, px = 1.0f / (half * scale);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            V p = {(x + 0.5f - half) / (half * scale), (y + 0.5f - half) / (half * scale)};
            float d = glyph(id, p, filled, 0.15f) / px;
            out[((size_t)y * size + x) * 4 + 3] = (uint8_t)(std::clamp(0.5f - d, 0.f, 1.f) * 255 + 0.5f);
        }
    return out;
}

static void png_cb(void* ctx, void* data, int size) {
    auto* v = (std::vector<uint8_t>*)ctx;
    v->insert(v->end(), (uint8_t*)data, (uint8_t*)data + size);
}

std::vector<uint8_t> encode_png(const std::vector<uint8_t>& rgba, int w, int h) {
    std::vector<uint8_t> out;
    stbi_write_png_to_func(png_cb, &out, w, h, 4, rgba.data(), w * 4);
    return out;
}
