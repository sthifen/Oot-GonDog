#include "render.hpp"

#include <SDL2/SDL_ttf.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <vector>

#include "gl.hpp"
#include "platform.hpp"
#include "stb_image_write.h"

namespace rd {
namespace {
constexpr int W = plat::W, H = plat::H;
#ifdef GD_PC
#define P plat::vista.p
void view() { glViewport(plat::vista.x, plat::vista.y, plat::vista.w, plat::vista.h); }
void cut(const SDL_Rect& r) {
    const float y = H - (r.y + r.h);
    const int x0 = (int)floorf(r.x * P), y0 = (int)floorf(y * P);
    glScissor(plat::vista.x + x0, plat::vista.y + y0, std::max(0, (int)ceilf((r.x + r.w) * P) - x0), std::max(0, (int)ceilf((y + r.h) * P) - y0));
}
#else
constexpr float P = 1;
void view() { glViewport(0, 0, W, H); }
void cut(const SDL_Rect& r) { glScissor(r.x, H - (r.y + r.h), std::max(0, r.w), std::max(0, r.h)); }
#endif

const char* kVS = R"(#version 330 core
layout(location=0) in vec2 aPos;
uniform vec2 uScreen;
out vec2 vPos;
void main(){ vPos=aPos; gl_Position=vec4(aPos.x/uScreen.x*2.0-1.0, 1.0-aPos.y/uScreen.y*2.0, 0.0, 1.0); }
)";

const char* kFS = R"(#version 330 core
in vec2 vPos;
out vec4 frag;
uniform int uMode;
uniform vec4 uRect;
uniform float uRadius;
uniform vec4 uC0;
uniform vec4 uC1;
uniform float uBorder;
uniform float uBlur;
uniform vec4 uUV;
uniform vec4 uSeg;
uniform float uAlpha;
uniform vec2 uScreen;
uniform sampler2D uTex;
float sdBox(vec2 p, vec2 c, vec2 hs, float r){ vec2 q=abs(p-c)-hs+vec2(r); return length(max(q,0.0))+min(max(q.x,q.y),0.0)-r; }
void main(){
  vec2 c = uRect.xy + uRect.zw*0.5; vec2 hs = uRect.zw*0.5;
  float r = min(uRadius, min(hs.x,hs.y));
  float d = sdBox(vPos,c,hs,r);
  vec4 col = uC0; float cov = 1.0;
  if(uMode==0){
    float t = clamp((vPos.y-uRect.y)/max(uRect.w,1.0),0.0,1.0);
    col = mix(uC0,uC1,t); cov = clamp(0.5-d,0.0,1.0);
  } else if(uMode==1){
    cov = clamp(0.5-(abs(d+uBorder*0.5)-uBorder*0.5),0.0,1.0);
  } else if(uMode==2){
    float s = max(uBlur,1.0);
    float x = clamp((d+s)/(2.0*s),0.0,1.0);
    cov = 1.0 - x*x*(3.0-2.0*x);
    cov *= cov;
    if(uBorder>0.5) cov *= clamp(d+0.5,0.0,1.0); // solo por fuera (brillo de foco)
  } else if(uMode==3){
    vec2 t = (vPos-uRect.xy)/uRect.zw;
    col = texture(uTex, mix(uUV.xy,uUV.zw,t)); cov = clamp(0.5-d,0.0,1.0);
  } else if(uMode==4){
    vec2 uv = vec2(vPos.x/uScreen.x, 1.0-vPos.y/uScreen.y);
    vec3 b = texture(uTex,uv).rgb;
    float t = clamp((vPos.y-uRect.y)/max(uRect.w,1.0),0.0,1.0);
    col = vec4(mix(b,uC0.rgb,uC0.a) + uC1.rgb*uC1.a*(1.0-t), 1.0);
    cov = clamp(0.5-d,0.0,1.0);
  } else if(uMode==5){
    vec2 a=uSeg.xy, e=uSeg.zw; vec2 pa=vPos-a, ba=e-a;
    float h=clamp(dot(pa,ba)/max(dot(ba,ba),1e-4),0.0,1.0);
    cov=clamp(0.5-(length(pa-ba*h)-uBorder*0.5),0.0,1.0);
  } else {
    vec2 t = (vPos-uRect.xy)/uRect.zw;
    float a = texture(uTex, mix(uUV.xy,uUV.zw,t)).a;
    col = vec4(uC0.rgb, uC0.a*a);
  }
  float a = col.a*cov*uAlpha;
  frag = vec4(col.rgb*a, a);
}
)";

const char* kVSQuad = R"(#version 330 core
out vec2 vUV;
void main(){ vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2); vUV=p; gl_Position=vec4(p*2.0-1.0,0.0,1.0); }
)";
const char* kFSDown = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex; uniform vec2 uHalf;
void main(){ vec4 s = texture(uTex,vUV)*4.0;
  s += texture(uTex,vUV-uHalf); s += texture(uTex,vUV+uHalf);
  s += texture(uTex,vUV+vec2(uHalf.x,-uHalf.y)); s += texture(uTex,vUV-vec2(uHalf.x,-uHalf.y));
  frag = s/8.0; }
)";
const char* kFSUp = R"(#version 330 core
in vec2 vUV; out vec4 frag; uniform sampler2D uTex; uniform vec2 uHalf;
void main(){ vec2 h=uHalf; vec4 s = texture(uTex,vUV+vec2(-h.x*2.0,0.0));
  s += texture(uTex,vUV+vec2(-h.x,h.y))*2.0; s += texture(uTex,vUV+vec2(0.0,h.y*2.0));
  s += texture(uTex,vUV+vec2(h.x,h.y))*2.0; s += texture(uTex,vUV+vec2(h.x*2.0,0.0));
  s += texture(uTex,vUV+vec2(h.x,-h.y))*2.0; s += texture(uTex,vUV+vec2(0.0,-h.y*2.0));
  s += texture(uTex,vUV+vec2(-h.x,-h.y))*2.0; frag = s/12.0; }
)";

GLuint g_prog, g_down, g_up, g_vao, g_vbo, g_qvao;
struct U {
    GLint mode, rect, radius, c0, c1, border, blur, uv, seg, alpha, screen, tex;
} u;
GLint g_down_half, g_up_half;

struct Target {
    GLuint fbo = 0, tex = 0;
    int w = 0, h = 0;
};
Target g_scene, g_lv[5];

struct Xf {
    float s = 1, tx = 0, ty = 0, a = 1;
};
std::vector<Xf> g_xf = {Xf{}};
std::vector<SDL_Rect> g_clip;
Tex g_white;

struct TextKey {
    std::string s;
    int size;
    bool bold;
    bool operator==(const TextKey& o) const { return size == o.size && bold == o.bold && s == o.s; }
};
struct TextKeyHash {
    size_t operator()(const TextKey& k) const { return std::hash<std::string>()(k.s) ^ (k.size * 131) ^ k.bold; }
};
struct TextEntry {
    Tex tex;
    int w, h;
    unsigned used;
    int dy = 0; // para que el renglón quede a la altura de siempre
};
std::unordered_map<TextKey, TextEntry, TextKeyHash> g_text;
std::map<std::pair<int, int>, TTF_Font*> g_fonts;
unsigned g_frame = 0;

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        fprintf(stderr, "shader: %s\n", log);
    }
    return s;
}
GLuint program(const char* vs, const char* fs) {
    GLuint p = glCreateProgram();
    GLuint a = compile(GL_VERTEX_SHADER, vs), b = compile(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    glDeleteShader(a);
    glDeleteShader(b);
    return p;
}

Target make_target(int w, int h) {
    Target t;
    t.w = w; t.h = h;
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return t;
}

// Letras del tema: Almendra para los títulos y Alegreya Sans para el resto. Lo que no traen sale con la del sistema.
enum Face { Body, Strong, Title, System, SystemBold };
TTF_Font* font(int size, int face) {
    auto k = std::make_pair(size, face);
    auto it = g_fonts.find(k);
    if (it != g_fonts.end()) return it->second;
    static const std::vector<uint8_t> own[] = {plat::asset("AlegreyaSans-Regular.ttf"), plat::asset("AlegreyaSans-Bold.ttf"), plat::asset("Almendra-Bold.ttf")};
    size_t n = 0;
    const void* data = face < System ? own[face].data() : plat::font_data(n);
    if (face < System) n = own[face].size();
    TTF_Font* f = n ? TTF_OpenFontRW(SDL_RWFromConstMem(data, (int)n), 1, face < System ? (int)lroundf(size * 1.13f) : size) : nullptr;
    if (f && face == SystemBold) TTF_SetFontStyle(f, TTF_STYLE_BOLD);
    if (f) TTF_SetFontHinting(f, size >= 28 || P > 1 ? TTF_HINTING_NONE : TTF_HINTING_LIGHT);
    return g_fonts[k] = f;
}
bool covers(TTF_Font* f, const std::string& s) {
    if (!f) return false;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        uint32_t u = n == 1 ? c : c & (0x7F >> n);
        for (int k = 1; k < n && i + k < s.size(); k++) u = u << 6 | (s[i + k] & 0x3F);
        if (!TTF_GlyphIsProvided32(f, u)) return false;
        i += n;
    }
    return true;
}

const Xf& xf() { return g_xf.back(); }

// Aplica la transformación actual a un rectángulo.
void tr(float& x, float& y, float& w, float& h) {
    const Xf& t = xf();
    x = x * t.s + t.tx;
    y = y * t.s + t.ty;
    w *= t.s;
    h *= t.s;
}

void quad(float x0, float y0, float x1, float y1) {
    float v[8] = {x0, y0, x1, y0, x0, y1, x1, y1};
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(v), v);
    glBindVertexArray(g_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void set_common(int mode, float x, float y, float w, float h, float r, Color c0, Color c1, float a) {
    glUseProgram(g_prog);
    glUniform1i(u.mode, mode);
    glUniform4f(u.rect, x, y, w, h);
    glUniform1f(u.radius, r);
    glUniform4f(u.c0, c0.r, c0.g, c0.b, c0.a);
    glUniform4f(u.c1, c1.r, c1.g, c1.b, c1.a);
    glUniform1f(u.alpha, a * xf().a);
}

void draw_shape(int mode, float x, float y, float w, float h, float r, Color c0, Color c1, float border = 0,
                float blur = 0, float a = 1) {
    tr(x, y, w, h);
    float s = xf().s;
    r *= s; border *= s; blur *= s;
    if (w <= 0 || h <= 0) return;
    set_common(mode, x, y, w, h, r, c0, c1, a);
    glUniform1f(u.border, border);
    glUniform1f(u.blur, blur);
    float pad = blur + 2;
    quad(x - pad, y - pad, x + w + pad, y + h + pad);
}

void blur_pass(GLuint prog, GLint half_loc, const Target& src, const Target& dst, float off) {
    glBindFramebuffer(GL_FRAMEBUFFER, dst.fbo);
    glViewport(0, 0, dst.w, dst.h);
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src.tex);
    glUniform2f(half_loc, off * 0.5f / src.w, off * 0.5f / src.h);
    glBindVertexArray(g_qvao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
} // namespace

Tex upload_rgba(int w, int h, const uint8_t* rgba) {
    Tex t;
    t.w = w; t.h = h;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

Tex upload_rgb(const Image& img) {
    if (img.empty()) return {};
    Tex t;
    t.w = img.w; t.h = img.h;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, img.w, img.h, 0, GL_RGB, GL_UNSIGNED_BYTE, img.px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

void destroy(Tex& t) {
    if (t.id) glDeleteTextures(1, &t.id);
    t = {};
}

bool init(std::string& err) {
    if (TTF_Init() < 0) { err = TTF_GetError(); return false; }
    g_prog = program(kVS, kFS);
    g_down = program(kVSQuad, kFSDown);
    g_up = program(kVSQuad, kFSUp);
    u.mode = glGetUniformLocation(g_prog, "uMode");
    u.rect = glGetUniformLocation(g_prog, "uRect");
    u.radius = glGetUniformLocation(g_prog, "uRadius");
    u.c0 = glGetUniformLocation(g_prog, "uC0");
    u.c1 = glGetUniformLocation(g_prog, "uC1");
    u.border = glGetUniformLocation(g_prog, "uBorder");
    u.blur = glGetUniformLocation(g_prog, "uBlur");
    u.uv = glGetUniformLocation(g_prog, "uUV");
    u.seg = glGetUniformLocation(g_prog, "uSeg");
    u.alpha = glGetUniformLocation(g_prog, "uAlpha");
    u.screen = glGetUniformLocation(g_prog, "uScreen");
    u.tex = glGetUniformLocation(g_prog, "uTex");
    g_down_half = glGetUniformLocation(g_down, "uHalf");
    g_up_half = glGetUniformLocation(g_up, "uHalf");

    glGenVertexArrays(1, &g_vao);
    glGenBuffers(1, &g_vbo);
    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 8, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenVertexArrays(1, &g_qvao);

    g_scene = make_target(W, H);
    for (int i = 0; i < 5; i++) g_lv[i] = make_target(W >> (i + 1), H >> (i + 1));
    uint8_t white[4] = {255, 255, 255, 255};
    g_white = upload_rgba(1, 1, white);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    return true;
}

void shutdown() {
    for (auto& [k, v] : g_text) destroy(v.tex);
    g_text.clear();
    for (auto& [k, f] : g_fonts)
        if (f) TTF_CloseFont(f);
    g_fonts.clear();
    TTF_Quit();
}

void begin_frame() {
    g_frame++;
#ifdef GD_PC
    static float was = 1;
    if (was != P) { // cambió el tamaño de la ventana: las letras se hacen otra vez
        was = P;
        for (auto& e : g_text) destroy(e.second.tex);
        g_text.clear();
    }
#endif
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    view();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(g_prog);
    glUniform2f(u.screen, W, H);
    glUniform1i(u.tex, 0);
    g_xf.assign(1, Xf{});
    g_clip.clear();
    glDisable(GL_SCISSOR_TEST);
}

void end_frame() {
    std::string path;
    if (plat::take_screenshot_request(path)) {
        std::vector<uint8_t> px(W * H * 4), flip(W * H * 4);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        for (int y = 0; y < H; y++) memcpy(&flip[y * W * 4], &px[(H - 1 - y) * W * 4], W * 4);
        for (int i = 0; i < W * H; i++) flip[i * 4 + 3] = 255;
        stbi_write_png(path.c_str(), W, H, 4, flip.data(), W * 4);
    }
    plat::swap();
    if (g_frame % 120 == 0) {
        for (auto it = g_text.begin(); it != g_text.end();) {
            if (g_frame - it->second.used > 300) {
                destroy(it->second.tex);
                it = g_text.erase(it);
            } else ++it;
        }
    }
}

void backdrop_begin() {
    glBindFramebuffer(GL_FRAMEBUFFER, g_scene.fbo);
    glViewport(0, 0, W, H);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

void backdrop_end(float strength) {
    glDisable(GL_BLEND);
    if (strength > 0) {
    blur_pass(g_down, g_down_half, g_scene, g_lv[0], 1.0f * strength);
    for (int i = 1; i < 5; i++) blur_pass(g_down, g_down_half, g_lv[i - 1], g_lv[i], 1.0f * strength);
    for (int i = 4; i >= 1; i--) blur_pass(g_up, g_up_half, g_lv[i], g_lv[i - 1], 1.0f * strength);
    }
    glEnable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    view();
    // Se copia la escena nítida a la pantalla.
    Tex sc{g_scene.tex, W, H};
    push(0, 0);
    g_xf.back() = Xf{};
    image_uv(sc, 0, 0, W, H, 0, 0, 1, 1, 0);
    pop();
    glActiveTexture(GL_TEXTURE0);
}

void rect(float x, float y, float w, float h, float r, Color c) { draw_shape(0, x, y, w, h, r, c, c); }
void rect_grad(float x, float y, float w, float h, float r, Color top, Color bottom) {
    draw_shape(0, x, y, w, h, r, top, bottom);
}
void stroke(float x, float y, float w, float h, float r, float width, Color c) {
    draw_shape(1, x, y, w, h, r, c, c, width);
}
void shadow(float x, float y, float w, float h, float r, float blur, Color c, float dy) {
    draw_shape(2, x, y + dy, w, h, r, c, c, 0, blur);
}
void glow(float x, float y, float w, float h, float r, float blur, Color c) {
    draw_shape(2, x, y, w, h, r, c, c, 1, blur);
}
void circle(float cx, float cy, float rad, Color c) { rect(cx - rad, cy - rad, rad * 2, rad * 2, rad, c); }
void ring(float cx, float cy, float rad, float width, Color c) {
    stroke(cx - rad, cy - rad, rad * 2, rad * 2, rad, width, c);
}

void line(float x0, float y0, float x1, float y1, float width, Color c) {
    const Xf& t = xf();
    x0 = x0 * t.s + t.tx; y0 = y0 * t.s + t.ty;
    x1 = x1 * t.s + t.tx; y1 = y1 * t.s + t.ty;
    width *= t.s;
    set_common(5, 0, 0, W, H, 0, c, c, 1);
    glUniform4f(u.seg, x0, y0, x1, y1);
    glUniform1f(u.border, width);
    float p = width + 2;
    quad(std::min(x0, x1) - p, std::min(y0, y1) - p, std::max(x0, x1) + p, std::max(y0, y1) + p);
}

void image_uv(const Tex& t, float x, float y, float w, float h, float r, float u0, float v0, float u1, float v1,
              float a) {
    if (!t.id) return;
    tr(x, y, w, h);
    r *= xf().s;
    set_common(3, x, y, w, h, r, {1, 1, 1, 1}, {1, 1, 1, 1}, a);
    glUniform4f(u.uv, u0, v0, u1, v1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.id);
    quad(x - 1, y - 1, x + w + 1, y + h + 1);
}

void image(const Tex& t, float x, float y, float w, float h, float r, float a, bool cover) {
    if (!t.id) return;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    if (cover) {
        float ar = (float)t.w / t.h, br = w / h;
        if (ar > br) {
            float k = br / ar;
            u0 = (1 - k) / 2; u1 = 1 - u0;
        } else {
            float k = ar / br;
            v0 = (1 - k) / 2; v1 = 1 - v0;
        }
    }
    image_uv(t, x, y, w, h, r, u0, v0, u1, v1, a);
}

void mask(const Tex& t, float x, float y, float w, float h, Color c) {
    if (!t.id) return;
    tr(x, y, w, h);
    set_common(6, x, y, w, h, 0, c, c, 1);
    glUniform4f(u.uv, 0, 0, 1, 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.id);
    quad(x, y, x + w, y + h);
}

void glass(float x, float y, float w, float h, float r, Color tint, float a) {
    tr(x, y, w, h);
    r *= xf().s;
    // Brillo superior muy sutil para dar volumen.
    set_common(4, x, y, w, h, r, tint, {1, 1, 1, 0.05f}, a);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_lv[0].tex);
    quad(x - 1, y - 1, x + w + 1, y + h + 1);
}

static TextEntry& text_entry(const std::string& s, int size, bool bold) {
    TextKey k{s, size, bold};
    auto it = g_text.find(k);
    if (it != g_text.end()) {
        it->second.used = g_frame;
        return it->second;
    }
    TextEntry e{{}, 0, 0, g_frame};
    TTF_Font* f = font(size, !bold ? Body : size >= 24 * P && s.find_first_of("0123456789/") == std::string::npos ? Title : Strong);
    if (!covers(f, s)) f = font(size, bold ? SystemBold : System);
    if (f) {
        e.dy = (int)lroundf(size * 1.069f) - TTF_FontAscent(f);
        SDL_Surface* su = TTF_RenderUTF8_Blended(f, s.c_str(), SDL_Color{255, 255, 255, 255});
        if (su) {
            SDL_Surface* cv = SDL_ConvertSurfaceFormat(su, SDL_PIXELFORMAT_ABGR8888, 0);
            SDL_FreeSurface(su);
            if (cv) {
                std::vector<uint8_t> px(cv->w * cv->h * 4);
                for (int y = 0; y < cv->h; y++) memcpy(&px[y * cv->w * 4], (uint8_t*)cv->pixels + y * cv->pitch, cv->w * 4);
                e.w = cv->w; e.h = cv->h;
                e.tex.w = cv->w; e.tex.h = cv->h;
                glGenTextures(1, &e.tex.id);
                glBindTexture(GL_TEXTURE_2D, e.tex.id);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, cv->w, cv->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                SDL_FreeSurface(cv);
            }
        }
    }
    return g_text[k] = e;
}

// El texto se rasteriza al tamaño real en pantalla (nítido aunque haya escala).
float text_w(const std::string& s, float size, bool bold) {
    if (s.empty()) return 0;
    float sc = xf().s * P;
    return text_entry(s, std::max(1, (int)lroundf(size * sc)), bold).w / sc;
}

static std::string ellipsize(const std::string& s, float size, float max_w, bool bold) {
    if (max_w <= 0 || text_w(s, size, bold) <= max_w) return s;
    std::string str = s;
    while (!str.empty() && text_w(str + "…", size, bold) > max_w) {
        do str.pop_back();
        while (!str.empty() && ((unsigned char)str.back() & 0xC0) == 0x80);
        if (!str.empty() && ((unsigned char)str.back() & 0xC0) == 0xC0) str.pop_back();
    }
    return str + "…";
}

float text(const std::string& s0, float x, float y, float size, Color c, Align al, float max_w, bool bold) {
    if (s0.empty()) return 0;
    std::string s = ellipsize(s0, size, max_w, bold);
    float sc = xf().s * P;
    TextEntry& e = text_entry(s, std::max(1, (int)lroundf(size * sc)), bold);
    if (!e.tex.id) return 0;
    float lw = e.w / sc;
    float dx = al == Left ? x : al == Center ? x - lw / 2.0f : x - lw;
    float X = dx * sc + xf().tx * P, Y = y * sc + xf().ty * P + e.dy, Wd = e.w / P, Hd = e.h / P;
    X = roundf(X) / P; Y = roundf(Y) / P;
    set_common(6, X, Y, Wd, Hd, 0, c, c, 1);
    glUniform4f(u.uv, 0, 0, 1, 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, e.tex.id);
    quad(X, Y, X + Wd, Y + Hd);
    return lw;
}

float text_wrap(const std::string& s, float x, float y, float size, Color c, float max_w, float line_h, Align al,
                bool bold, int max_lines) {
    if (line_h <= 0) line_h = size * 1.4f;
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= s.size()) {
        size_t nl = s.find('\n', start);
        std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        std::string cur;
        size_t p = 0;
        while (true) {
            size_t sp = para.find(' ', p);
            std::string word = para.substr(p, sp == std::string::npos ? std::string::npos : sp - p);
            std::string test = cur.empty() ? word : cur + " " + word;
            if (!cur.empty() && text_w(test, size, bold) > max_w) {
                lines.push_back(cur);
                cur = word;
            } else cur = test;
            if (sp == std::string::npos) break;
            p = sp + 1;
        }
        lines.push_back(cur);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    if (max_lines > 0 && (int)lines.size() > max_lines) {
        lines.resize(max_lines);
        lines.back() = ellipsize(lines.back() + " …………", size, max_w, bold);
    }
    float yy = y;
    for (auto& l : lines) {
        text(l, x, yy, size, c, al, max_w, bold);
        yy += line_h;
    }
    return yy - y;
}

void clip_push(float x, float y, float w, float h) {
    tr(x, y, w, h);
    SDL_Rect r{(int)floorf(x), (int)floorf(y), (int)ceilf(w), (int)ceilf(h)};
    if (!g_clip.empty()) {
        SDL_Rect p = g_clip.back(), o;
        if (!SDL_IntersectRect(&p, &r, &o)) o = {0, 0, 0, 0};
        r = o;
    }
    g_clip.push_back(r);
    glEnable(GL_SCISSOR_TEST);
    cut(r);
}

void clip_pop() {
    g_clip.pop_back();
    if (g_clip.empty()) glDisable(GL_SCISSOR_TEST);
    else {
        SDL_Rect r = g_clip.back();
        cut(r);
    }
}

void push(float dx, float dy, float s, float a, float ox, float oy) {
    Xf p = xf(), n;
    n.s = p.s * s;
    n.tx = p.s * ((-ox) * s + ox + dx) + p.tx;
    n.ty = p.s * ((-oy) * s + oy + dy) + p.ty;
    n.a = p.a * a;
    g_xf.push_back(n);
}
void pop() {
    if (g_xf.size() > 1) g_xf.pop_back();
}
float cur_alpha() { return xf().a; }

void read_rgba(int x, int y, int w, int h, uint8_t* out) {
    glReadPixels(x, H - y - h, w, h, GL_RGBA, GL_UNSIGNED_BYTE, out);
}
} // namespace rd
