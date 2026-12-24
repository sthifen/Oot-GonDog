#include "ui.hpp"

#include <map>

#include "icons.hpp"

namespace ui {
Tokens T;
float g_time = 0;

void init_tokens(bool dark) {
    if (dark) {
        T = {true,
             rd::hex(0xF5F5F7), rd::hex(0xA1A1A6), rd::hex(0xFFFFFF, 0.35f),
             rd::hex(0x1C1C1E, 0.58f), rd::hex(0x2C2C2E, 0.72f), rd::hex(0xFFFFFF, 0.10f),
             rd::hex(0xFFFFFF, 0.08f), rd::hex(0x34D399), rd::hex(0x10B981), rd::hex(0x022C22),
             rd::hex(0x000000, 0.45f), rd::hex(0xFFFFFF, 0.07f)};
    } else {
        T = {false,
             rd::hex(0x1D1D1F), rd::hex(0x6E6E73), rd::hex(0x000000, 0.28f),
             rd::hex(0xFFFFFF, 0.60f), rd::hex(0xFFFFFF, 0.80f), rd::hex(0xFFFFFF, 0.55f),
             rd::hex(0x000000, 0.07f), rd::hex(0x047857), rd::hex(0x10B981), rd::hex(0xFFFFFF),
             rd::hex(0x0F172A, 0.18f), rd::hex(0x000000, 0.05f)};
    }
}

void Focus::to(float X, float Y, float W, float H, float R, float dt) {
    if (!init) {
        x.x = X; y.x = Y; w.x = W; h.x = H; r.x = R;
        init = true;
    }
    x.step(X, dt); y.step(Y, dt); w.step(W, dt); h.step(H, dt); r.step(R, dt);
    glow = approach(glow, 1, 8, dt);
}

void Focus::draw(float alpha) {
    if (!init) return;
    float pulse = 0.5f + 0.5f * sinf(g_time * 3.2f);
    float X = x.x - 4, Y = y.x - 4, Wd = w.x + 8, Hd = h.x + 8, R = r.x + 4;
    rd::glow(X, Y, Wd, Hd, R, 16, rd::alpha(T.accent2, (0.35f + 0.25f * pulse) * alpha * glow));
    rd::stroke(X, Y, Wd, Hd, R, 3, rd::alpha(T.accent2, alpha * glow));
}

rd::Tex glyph(int id, bool filled) {
    static std::map<std::pair<int, bool>, rd::Tex> cache;
    auto k = std::make_pair(id, filled);
    auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const int S = 96;
    auto px = draw_glyph_mask(id, S, filled);
    return cache[k] = rd::upload_rgba(S, S, px.data());
}

void icon(int id, float cx, float cy, float size, Color c, bool filled) {
    rd::mask(glyph(id, filled), cx - size / 2, cy - size / 2, size, size, c);
}

void card_shadow(float x, float y, float w, float h, float r, float lift) {
    rd::shadow(x, y, w, h, r, 10 + 18 * lift, rd::alpha(T.shadow, 0.55f + 0.45f * lift), 4 + 8 * lift);
}

void panel(float x, float y, float w, float h, float r, float alpha, bool strong) {
    rd::shadow(x, y, w, h, r, 28, rd::alpha(T.shadow, 0.9f * alpha), 10);
    rd::glass(x, y, w, h, r, strong ? T.glass_hi : T.glass, alpha);
    rd::stroke(x, y, w, h, r, 1, rd::alpha(T.edge, alpha));
}

void button(float x, float y, float w, float h, const std::string& label, int gid, bool primary, float alpha) {
    if (primary) {
        rd::shadow(x, y, w, h, h / 2, 16, rd::alpha(T.accent, 0.35f * alpha), 6);
        rd::rect_grad(x, y, w, h, h / 2, rd::alpha(rd::hex(0x34D399), alpha), rd::alpha(rd::hex(0x059669), alpha));
        rd::stroke(x, y, w, h, h / 2, 1, rd::hex(0xFFFFFF, 0.25f * alpha));
    } else {
        rd::rect(x, y, w, h, h / 2, rd::alpha(T.field, alpha * 1.4f));
        rd::stroke(x, y, w, h, h / 2, 1, rd::alpha(T.line, alpha));
    }
    Color fg = primary ? rd::hex(0xFFFFFF, alpha) : rd::alpha(T.text, alpha);
    float tw = rd::text_w(label, 20, true);
    float gw = gid >= 0 ? 26 : 0;
    float total = tw + gw + (gid >= 0 ? 10 : 0);
    float sx = x + (w - total) / 2;
    if (gid >= 0) icon(gid, sx + gw / 2, y + h / 2, 24, fg);
    rd::text(label, sx + gw + (gid >= 0 ? 10 : 0), y + h / 2 - 14, 20, fg, rd::Left, 0, true);
}

void chip(float x, float y, float w, float h, const std::string& label, bool selected) {
    if (selected) {
        rd::rect(x, y, w, h, h / 2, T.accent);
        rd::text(label, x + w / 2, y + h / 2 - 13, 18, T.on_accent, rd::Center, w - 16, true);
    } else {
        rd::rect(x, y, w, h, h / 2, T.field);
        rd::stroke(x, y, w, h, h / 2, 1, T.line);
        rd::text(label, x + w / 2, y + h / 2 - 13, 18, T.text, rd::Center, w - 16);
    }
}

void spinner(float cx, float cy, float r, Color c) {
    for (int i = 0; i < 10; i++) {
        float a = g_time * 5.0f + i * 0.628f;
        float k = (i + 1) / 10.0f;
        rd::circle(cx + cosf(a) * r, cy + sinf(a) * r, 2.0f + 2.5f * k, rd::alpha(c, k));
    }
}

void btn_badge(float x, float y, const char* b, float size) {
    // Pastilla para ZL/ZR/+/−, círculo para letras.
    float tw = rd::text_w(b, size * 0.56f, true);
    float w = std::max(size, tw + size * 0.55f);
    rd::rect(x, y, w, size, size / 2, T.dark ? rd::hex(0xFFFFFF, 0.92f) : rd::hex(0x1D1D1F, 0.88f));
    rd::text(b, x + w / 2, y + size * 0.5f - size * 0.40f, size * 0.56f, T.dark ? rd::hex(0x1D1D1F) : rd::hex(0xFFFFFF),
             rd::Center, 0, true);
}

static float badge_w(const std::string& b, float size) {
    return std::max(size, rd::text_w(b, size * 0.56f, true) + size * 0.55f);
}

float hints_width(const std::vector<std::pair<std::string, std::string>>& h) {
    float w = 0;
    for (auto& [b, l] : h) w += badge_w(b, 26) + 8 + rd::text_w(l, 18) + 22;
    return w + 20;
}

void hints(const std::vector<std::pair<std::string, std::string>>& h, float alpha) {
    if (h.empty()) return;
    float w = hints_width(h);
    float x = plat::W - 24 - w, y = plat::H - 24 - 46;
    rd::push(0, 0, 1, alpha);
    panel(x, y, w, 46, 23, 1, true);
    float cx = x + 16;
    for (auto& [b, l] : h) {
        btn_badge(cx, y + 10, b.c_str(), 26);
        cx += badge_w(b, 26) + 8;
        rd::text(l, cx, y + 9, 18, T.text);
        cx += rd::text_w(l, 18) + 22;
    }
    rd::pop();
}

bool hit(const Input& in, float x, float y, float w, float h) {
    return in.tx >= x && in.tx < x + w && in.ty >= y && in.ty < y + h;
}
} // namespace ui
