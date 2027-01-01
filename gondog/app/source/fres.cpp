#include "language.hpp"
#include "fres.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <stdexcept>

namespace fres {
namespace {
void need(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(std::string(tr_ui("El modelo no es como se esperaba: ", "Unexpected model data in ")) + what);
}
template <class T> T rd(const Bytes& d, uint64_t a) {
    need(a <= d.size() && d.size() - a >= sizeof(T), tr_ui("lectura fuera", "invalid read"));
    T v;
    memcpy(&v, &d[a], sizeof(T));
    return v;
}
template <class T> void wr(Bytes& d, uint64_t a, T v) {
    need(a <= d.size() && d.size() - a >= sizeof(T), tr_ui("escritura fuera", "invalid write"));
    memcpy(&d[a], &v, sizeof(T));
}
uint64_t al(uint64_t n, uint64_t a) { return (n + a - 1) & ~(a - 1); }

// Transformación 3x4 (la última fila es 0 0 0 1).
struct Xf {
    double m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
};
Xf operator*(const Xf& a, const Xf& b) {
    Xf r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) {
            r.m[i][j] = j == 3 ? a.m[i][3] : 0;
            for (int k = 0; k < 3; k++) r.m[i][j] += a.m[i][k] * b.m[k][j];
        }
    return r;
}
Xf inv(const Xf& a) {
    const auto& m = a.m;
    auto c = [&](int i, int j) {
        int p = (i + 1) % 3, q = (i + 2) % 3, r = (j + 1) % 3, s = (j + 2) % 3;
        return m[p][r] * m[q][s] - m[p][s] * m[q][r];
    };
    double det = m[0][0] * c(0, 0) + m[0][1] * c(0, 1) + m[0][2] * c(0, 2);
    need(std::fabs(det) > 1e-12, tr_ui("matriz", "matrix"));
    Xf r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = c(j, i) / det;
    for (int i = 0; i < 3; i++) r.m[i][3] = -(r.m[i][0] * m[0][3] + r.m[i][1] * m[1][3] + r.m[i][2] * m[2][3]);
    return r;
}

struct Shape {
    uint64_t a, v, base;
    std::string name;
    uint32_t skin, nsk, nmesh, stride, n;
    std::map<std::string, std::pair<uint32_t, uint32_t>> at; // nombre -> formato, lugar
};
struct Sec { uint64_t ptr; uint32_t pos, size, first, count; };

struct Model {
    const Bytes& d;
    uint64_t fm, sk, rlt, P;
    uint32_t nb, ns, nr;
    std::vector<std::string> names;
    std::vector<int> par;
    std::vector<Xf> world;
    std::map<std::string, int> idx;
    std::vector<uint16_t> m2b;
    Sec sec[6];
    std::vector<Shape> shapes;

    uint64_t q(uint64_t a) const { return rd<uint64_t>(d, a); }
    uint32_t u4(uint64_t a) const { return rd<uint32_t>(d, a); }
    uint32_t u2(uint64_t a) const { return rd<uint16_t>(d, a); }
    std::string str(uint64_t a) const {
        uint32_t n = u2(a);
        need(a + 2 + n <= d.size(), tr_ui("texto", "text"));
        return std::string((const char*)&d[a + 2], n);
    }
    explicit Model(const Bytes& data) : d(data) {
        need(d.size() > 0x100 && !memcmp(&d[0], "FRES", 4), "FRES");
        fm = q(0x28);
        need(u4(fm) == 0x4C444D46, "FMDL");
        sk = q(fm + 0x18);
        need(u4(sk) == 0x4C4B5346, "FSKL");
        nb = u2(sk + 0x38); ns = u2(sk + 0x3A); nr = u2(sk + 0x3C);
        uint64_t b = q(sk + 0x10);
        for (uint32_t i = 0; i < nb; i++) {
            uint64_t a = b + 0x58 * i;
            names.push_back(str(q(a)));
            int p = rd<int16_t>(d, a + 0x22);
            need(p < (int)i, tr_ui("orden de huesos", "bone order"));
            par.push_back(p);
            double f[10];
            for (int k = 0; k < 10; k++) f[k] = rd<float>(d, a + 0x30 + 4 * k);
            double cx = cos(f[3]), sx = sin(f[3]), cy = cos(f[4]), sy = sin(f[4]), cz = cos(f[5]), sz = sin(f[5]);
            const double r[3][3] = {{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx},
                                    {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
                                    {-sy, cy * sx, cy * cx}};
            Xf x;
            for (int k = 0; k < 3; k++) {
                for (int j = 0; j < 3; j++) x.m[k][j] = r[k][j] * f[j];
                x.m[k][3] = f[7 + k];
            }
            world.push_back(p < 0 ? x : world[p] * x);
            idx[names.back()] = i;
        }
        uint64_t mb = q(sk + 0x18);
        for (uint32_t i = 0; i < ns + nr; i++) {
            m2b.push_back(u2(mb + 2 * i));
            need(m2b.back() < nb, tr_ui("paleta", "palette"));
        }
        rlt = u4(0x18);
        for (int k = 0; k < 6; k++) {
            uint64_t a = rlt + 0x10 + 0x18 * k;
            sec[k] = {q(a), u4(a + 8), u4(a + 12), u4(a + 16), u4(a + 20)};
        }
        P = sec[1].pos;
        for (uint32_t k = 0, n = u2(fm + 0x6A); k < n; k++) {
            Shape s;
            s.a = q(fm + 0x28) + 0x60 * k;
            s.v = q(s.a + 0x10);
            s.name = str(q(s.a + 8));
            s.skin = u2(s.a + 0x58);
            s.nsk = rd<uint8_t>(d, s.a + 0x5A);
            s.nmesh = rd<uint8_t>(d, s.a + 0x5B);
            s.base = P + u4(s.v + 0x48);
            s.stride = u4(q(s.v + 0x38));
            s.n = u4(s.v + 0x50);
            uint64_t A = q(s.v + 8);
            for (uint32_t j = 0, na = rd<uint8_t>(d, s.v + 0x4C); j < na; j++) {
                uint64_t o = A + 16 * j;
                s.at[str(q(o))] = {(uint32_t)rd<uint8_t>(d, o + 8) << 8 | rd<uint8_t>(d, o + 9), u2(o + 12)};
            }
            shapes.push_back(s);
        }
    }
    // Componentes de un byte de un atributo (índices y pesos); 0 si no está.
    int width(const Shape& s, const char* name, bool weight) const {
        auto it = s.at.find(name);
        if (it == s.at.end()) return 0;
        uint32_t f = it->second.first;
        int n = f == (weight ? 0x10Bu : 0x30Bu) ? 4 : f == (weight ? 0x109u : 0x309u) ? 2 : f == (weight ? 0x102u : 0x302u) ? 1 : 0;
        need(n && it->second.second + n <= s.stride, tr_ui("formato de los huesos", "bone format"));
        return n;
    }
};

struct BoneTo { std::string to, anchor; };

int digit(const std::string& n) { // el primer _N
    for (size_t i = 0; i + 1 < n.size(); i++)
        if (n[i] == '_' && isdigit((unsigned char)n[i + 1])) return n[i + 1] - '0';
    throw std::runtime_error(tr_ui("El modelo no es como se esperaba: hueso ", "Unexpected bone data in ") + n);
}
int skirt_level(const std::string& n, const char* pre) { // pre N _
    size_t k = strlen(pre);
    return n.size() > k + 1 && !n.compare(0, k, pre) && isdigit((unsigned char)n[k]) && n[k + 1] == '_' ? n[k] - '0' : -1;
}

std::map<std::string, BoneTo> bone_map(const Model& L, const Model& O) {
    auto has = [&](const std::string& n) { return L.idx.count(n) != 0; };
    auto starts = [](const std::string& n, const char* p) { return !n.compare(0, strlen(p), p); };
    std::map<int, std::vector<std::string>> skirt;
    for (auto& n : L.names) {
        int k = skirt_level(n, "Ph_Skirt_");
        if (k < 0) k = skirt_level(n, "Ph_SkirtAdult_");
        if (k >= 0) skirt[k].push_back(n);
    }
    auto ang = [](const Model& m, const std::string& n) {
        const Xf& w = m.world[m.idx.at(n)];
        return atan2(w.m[0][3], w.m[2][3]);
    };
    auto dist = [](double a, double b) {
        double x = fmod(a - b + M_PI, 2 * M_PI);
        return fabs((x < 0 ? x + 2 * M_PI : x) - M_PI);
    };
    std::map<std::string, BoneTo> out;
    for (size_t i = 0; i < O.names.size(); i++) {
        const std::string& n = O.names[i];
        std::string side = !n.empty() && (n.back() == 'L' || n.back() == 'R') ? n.substr(n.size() - 1) : "", t, a;
        int g = skirt_level(n, "Ph_Skirt_");
        if (g >= 0) {
            need(!skirt.empty(), tr_ui("falda", "skirt"));
            auto lv = skirt.find(std::min(g, skirt.rbegin()->first));
            need(lv != skirt.end(), tr_ui("falda", "skirt"));
            double best = 1e9, x = ang(O, n);
            for (auto& k : lv->second)
                if (double e = dist(ang(L, k), x); e < best) { best = e; t = k; }
            a = "Skl_Root";
            // La falda larga tapa las piernas: lo de abajo va con ellas.
            if (g >= 2 && !side.empty()) t = (g >= 5 ? "Leg_2_" : "Leg_1_") + side;
        } else if (n == "Ph_Skirt") { t = "Waist"; a = "Skl_Root"; }
        else if (starts(n, "Ph_HairBack")) {
            int k = digit(n);
            t = k < 3 ? "Ph_BackHair_1" : k == 3 ? "Neck" : "Spine_2";
            a = "Head";
        } else if (starts(n, "Ph_HairFront_") || starts(n, "Ph_FrontHair_")) {
            int k = digit(n);
            t = k == 1 ? "Hair_Root" : std::string("Ph_FrontHair_") + (side == "L" ? "A" : "F") + "_" + std::to_string(std::min(k, 3));
            if (k != 1 && !has(t)) t.clear();
            a = "Head";
        } else if (starts(n, "Ph_HairSide_")) {
            std::string k = std::to_string(std::min(digit(n), 3));
            t = "Ph_SideHairAdult_" + k + "_" + side;
            if (!has(t)) t = "Ph_SideHair_" + k + "_" + side + "_1";
            if (!has(t)) t.clear();
            a = "Head";
        } else if (has(n)) t = a = n;
        if (t.empty()) {
            need(O.par[i] >= 0, tr_ui("hueso raíz", "root bone"));
            BoneTo& p = out[O.names[O.par[i]]];
            t = p.to;
            a = p.anchor;
        }
        int p = i;
        while (p >= 0 && O.names[p] != "Head") p = O.par[p];
        if (p >= 0) a = "Head";
        need(has(t), tr_ui("hueso del jugador", "player bone"));
        out[n] = {t, a};
    }
    return out;
}
std::map<std::string, Xf> anchors(const Model& L, const Model& O) {
    std::map<std::string, Xf> T;
    for (size_t i = 0; i < O.names.size(); i++) {
        auto it = L.idx.find(O.names[i]);
        if (it == L.idx.end()) continue;
        const Xf &lw = L.world[it->second], &ow = O.world[i];
        Xf w = lw * inv(ow);
        if ((w.m[0][0] + w.m[1][1] + w.m[2][2] - 1) / 2 < 0.5) { // ejes distintos, no pose distinta: el giro del padre
            w = Xf();
            if (O.par[i] >= 0)
                if (auto p = T.find(O.names[O.par[i]]); p != T.end()) w = p->second;
            for (int r = 0; r < 3; r++)
                w.m[r][3] = lw.m[r][3] - (w.m[r][0] * ow.m[0][3] + w.m[r][1] * ow.m[1][3] + w.m[r][2] * ow.m[2][3]);
        }
        T[O.names[i]] = w;
    }
    return T;
}

// Datos nuevos al final de la sección 0, con sus punteros.
struct Pool {
    uint64_t base;
    Bytes b;
    std::vector<uint64_t> ptr;
    uint64_t put(const void* p, size_t n, uint64_t a = 8) {
        b.resize(al(base + b.size(), a) - base);
        uint64_t at = base + b.size();
        b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n);
        return at;
    }
    uint64_t text(const std::string& t) {
        std::string s((size_t)2, '\0');
        s[0] = (char)(t.size() & 255);
        s[1] = (char)(t.size() >> 8);
        s += t;
        s += '\0';
        return put(s.data(), s.size(), 2);
    }
    void p(uint64_t at, uint64_t to) { wr<uint64_t>(b, at - base, to); ptr.push_back(at); }
};
uint64_t copy_dict(const Model& L, uint64_t at, Pool& po) {
    uint32_t n = L.u4(at + 4);
    need(at + 8 + 16 * (n + 1ull) <= L.d.size(), tr_ui("diccionario", "dictionary"));
    uint64_t d = po.put(&L.d[at], 8 + 16 * (n + 1));
    for (uint32_t k = 0; k <= n; k++) {
        uint64_t o = 8 + 16 * k + 8;
        po.p(d + o, po.text(L.str(L.q(at + o))));
    }
    return d;
}

// Diccionario de nombres (árbol Patricia): nodos (bit, izquierda, derecha).
struct Node { uint32_t bit; uint16_t l, r; };
int name_bit(const std::string& s, int64_t b) {
    if (b < 0 || (uint64_t)b >= s.size() * 8) return 0;
    return ((uint8_t)s[s.size() - 1 - b / 8] >> (b % 8)) & 1;
}
std::vector<Node> trie(const std::vector<std::string>& names) {
    struct N { std::string data; int64_t bit; int par, ch[2]; };
    std::vector<N> v = {{"", -1, 0, {0, 0}}};
    auto mism = [](const std::string& a, const std::string& b) -> int64_t {
        for (int64_t i = 0, n = 8 * std::max(a.size(), b.size()); i < n; i++)
            if (name_bit(a, i) != name_bit(b, i)) return i;
        return -1;
    };
    for (auto& t : names) {
        int cur = 0, me = v.size();
        int64_t b;
        if (v[0].ch[0]) {
            int prev, node = v[0].ch[0];
            do {
                prev = node;
                node = v[node].ch[name_bit(t, v[node].bit)];
            } while (v[node].bit > v[prev].bit);
            b = mism(v[node].data, t);
            cur = prev;
        } else b = mism("", t);
        while (b < v[v[cur].par].bit) cur = v[cur].par;
        N n{t, b, 0, {me, me}};
        need(b >= 0 && b != v[cur].bit, tr_ui("nombres de materiales", "material names"));
        if (b < v[cur].bit) {
            int p = v[cur].par;
            n.par = p;
            n.ch[name_bit(t, b) ^ 1] = cur;
            v[p].ch[p ? name_bit(t, v[p].bit) : 0] = me;
            v[cur].par = me;
        } else {
            int k = cur ? name_bit(t, v[cur].bit) : 0;
            n.par = cur;
            n.ch[name_bit(t, b) ^ 1] = v[cur].ch[k];
            v[cur].ch[k] = me;
        }
        v.push_back(n);
    }
    std::vector<Node> out;
    for (auto& n : v) out.push_back({(uint32_t)n.bit, (uint16_t)n.ch[0], (uint16_t)n.ch[1]});
    return out;
}
int find(const std::vector<Node>& v, const std::vector<std::string>& names, const std::string& t) {
    int p = 0, c = v[0].l;
    while (c && (!p || v[c].bit > v[p].bit)) {
        p = c;
        c = name_bit(t, v[c].bit) ? v[c].r : v[c].l;
    }
    return c && names[c - 1] == t ? c - 1 : -1;
}

Bytes assemble(const Model& O, Bytes& d, Pool& po, const std::set<uint64_t>& mine) {
    struct Ent { uint32_t pos; uint16_t ns; uint8_t no, sk; };
    const uint64_t P = O.P, rl = O.rlt, ns0 = po.base + po.b.size(), newP = std::max(al(ns0, 0x1000), P), dl = newP - P;
    uint32_t ne = 0;
    for (auto& s : O.sec) ne += s.count;
    std::vector<Ent> E;
    for (uint32_t e = 0; e < ne; e++) {
        uint64_t a = rl + 0x10 + 6 * 0x18 + 8ull * e;
        E.push_back({rd<uint32_t>(d, a), rd<uint16_t>(d, a + 4), rd<uint8_t>(d, a + 6), rd<uint8_t>(d, a + 7)});
    }
    size_t seen = 0;
    for (auto& e : E)
        for (uint32_t a = 0; a < e.ns; a++)
            for (uint32_t b = 0; b < e.no; b++) {
                uint64_t p = e.pos + (uint64_t)a * (e.no + e.sk) * 8 + b * 8, v = rd<uint64_t>(d, p);
                if (mine.count(p)) seen++;
                else if (v >= P && v < 1ull << 40) wr<uint64_t>(d, p, v + dl);
            }
    need(seen == mine.size(), tr_ui("punteros", "pointers"));
    auto mv = [&](uint64_t p) { return (uint32_t)(p >= P ? p + dl : p); };
    for (auto& e : E) e.pos = mv(e.pos);
    std::vector<Ent> add;
    std::sort(po.ptr.begin(), po.ptr.end());
    for (uint64_t a : po.ptr) {
        if (!add.empty()) {
            Ent& l = add.back();
            uint64_t gap = a - l.pos;
            if (l.sk && l.pos + (uint64_t)l.ns * (1 + l.sk) * 8 == a && l.ns < 0xFFFF) { l.ns++; continue; }
            if (l.ns == 1 && !l.sk && gap > 8 && gap <= 0x58 && gap % 8 == 0) { l.sk = gap / 8 - 1; l.ns = 2; continue; }
        }
        add.push_back({(uint32_t)a, 1, 1, 0});
    }
    E.insert(E.begin() + O.sec[0].count, add.begin(), add.end());
    Bytes out(d.begin(), d.begin() + al(O.sec[0].pos + O.sec[0].size, 8));
    need(out.size() == po.base && rl >= P && rl <= d.size(), tr_ui("secciones", "sections"));
    out.insert(out.end(), po.b.begin(), po.b.end());
    out.resize(newP);
    out.insert(out.end(), d.begin() + P, d.begin() + rl);
    uint32_t nr = out.size(), first = 0;
    Bytes h(d.begin() + rl, d.begin() + rl + 0x10 + 6 * 0x18);
    wr<uint32_t>(h, 4, nr);
    for (int k = 0; k < 6; k++) {
        const Sec& s = O.sec[k];
        uint64_t a = 0x10 + 0x18 * k;
        uint32_t cnt = s.count + (k ? 0 : add.size());
        wr<uint32_t>(h, a + 8, mv(s.pos));
        wr<uint32_t>(h, a + 12, k ? s.size : (uint32_t)ns0);
        wr<uint32_t>(h, a + 16, first);
        wr<uint32_t>(h, a + 20, cnt);
        first += cnt;
    }
    out.insert(out.end(), h.begin(), h.end());
    static_assert(sizeof(Ent) == 8);
    out.insert(out.end(), (uint8_t*)E.data(), (uint8_t*)(E.data() + E.size()));
    wr<uint32_t>(out, 0x18, nr);
    wr<uint32_t>(out, 0x1C, out.size());
    return out;
}
} // namespace

Bytes transplant(const Bytes& player, const Bytes& other) {
    const Model L(player), O(other);
    Bytes d = other;
    auto bm = bone_map(L, O);
    auto T = anchors(L, O);
    const size_t np = O.m2b.size();
    std::vector<int> tgt(np);
    std::vector<Xf> anc(np);
    for (size_t i = 0; i < np; i++) {
        const BoneTo& b = bm.at(O.names[O.m2b[i]]);
        tgt[i] = L.idx.at(b.to);
        auto a = T.find(b.anchor);
        need(a != T.end(), tr_ui("ancla", "anchor"));
        anc[i] = a->second;
    }
    // Huesos y pesos de cada vértice; de paso, la paleta que hace falta.
    struct Skin { int n; std::vector<uint8_t> i; std::vector<double> w; };
    std::vector<Skin> skins;
    std::set<int> smooth, rigid;
    for (auto& s : O.shapes) {
        Skin k;
        need(s.stride && s.n && s.base + (uint64_t)s.stride * s.n <= d.size(), tr_ui("vértices", "vertices"));
        int wi[2] = {O.width(s, "_i0", false), O.width(s, "_i1", false)}, ww[2] = {O.width(s, "_w0", true), O.width(s, "_w1", true)};
        int have = ww[0] + ww[1];
        k.n = have ? std::min<int>(std::max(1u, s.nsk), have) : 1;
        need(wi[0] + wi[1] >= k.n, tr_ui("pesos", "weights"));
        for (uint32_t v = 0; v < s.n; v++) {
            const uint8_t* p = &d[s.base + (uint64_t)v * s.stride];
            for (int c = 0; c < k.n; c++) {
                uint8_t i = c < wi[0] ? p[s.at.at("_i0").second + c] : p[s.at.at("_i1").second + c - wi[0]];
                double w = !have ? 1 : (c < ww[0] ? p[s.at.at("_w0").second + c] : p[s.at.at("_w1").second + c - ww[0]]) / 255.0;
                need(i < np || w == 0, tr_ui("índice de hueso", "bone index"));
                k.i.push_back(i);
                k.w.push_back(w);
                if (w > 0) (s.nsk == 1 ? rigid : smooth).insert(tgt[i]);
            }
        }
        skins.push_back(std::move(k));
    }
    std::vector<uint16_t> pal(smooth.begin(), smooth.end());
    std::map<int, int> pal_s, pal_r;
    for (int b : smooth) { int k = pal_s.size(); pal_s[b] = k; }
    for (int b : rigid) { int k = pal_s.size() + pal_r.size(); pal_r[b] = k; pal.push_back(b); }
    need(pal.size() < 256, tr_ui("demasiados huesos", "too many bones"));

    std::vector<std::pair<uint64_t, std::vector<uint16_t>>> grow;
    for (size_t si = 0; si < O.shapes.size(); si++) {
        const Shape& s = O.shapes[si];
        const Skin& k = skins[si];
        const bool one = s.nsk == 1;
        auto& pl = one ? pal_r : pal_s;
        std::vector<Xf> an = anc, back;
        std::vector<uint8_t> J(np);
        for (size_t i = 0; i < np; i++) {
            if (one) an[i] = inv(L.world[tgt[i]]) * (an[i] * O.world[O.m2b[i]]);
            auto it = pl.find(tgt[i]);
            J[i] = it == pl.end() ? 0 : it->second;
        }
        auto pos = s.at.find("_p0");
        need(pos != s.at.end() && pos->second.first == 0x518 && pos->second.second + 12 <= s.stride, tr_ui("posiciones", "positions"));
        std::set<int> used;
        for (uint32_t v = 0; v < s.n; v++) {
            uint8_t* p = &d[s.base + (uint64_t)v * s.stride];
            double A[3][4] = {}, sum = 0;
            for (int c = 0; c < k.n; c++) {
                double w = k.w[(size_t)v * k.n + c];
                if (w == 0) continue;
                uint8_t i = k.i[(size_t)v * k.n + c];
                sum += w;
                used.insert(tgt[i]);
                for (int r = 0; r < 3; r++)
                    for (int q = 0; q < 4; q++) A[r][q] += w * an[i].m[r][q];
            }
            need(fabs(sum - 1) < 0.02, tr_ui("suma de pesos", "total bone weight"));
            for (auto& r : A)
                for (double& q : r) q /= sum;
            float x[3], y[3];
            memcpy(x, p + pos->second.second, 12);
            for (int r = 0; r < 3; r++) y[r] = (float)(A[r][0] * x[0] + A[r][1] * x[1] + A[r][2] * x[2] + A[r][3]);
            memcpy(p + pos->second.second, y, 12);
            for (const char* nm : {"_n0", "_t0"}) {
                auto it = s.at.find(nm);
                if (it == s.at.end()) continue;
                need(it->second.first == 0x20E && it->second.second + 4 <= s.stride, tr_ui("normales", "normals"));
                uint32_t u;
                memcpy(&u, p + it->second.second, 4);
                double n[3], o[3], len = 0;
                for (int c = 0; c < 3; c++) n[c] = ((int)((u >> (10 * c) & 1023) ^ 512) - 512) / 511.0;
                for (int r = 0; r < 3; r++) { o[r] = A[r][0] * n[0] + A[r][1] * n[1] + A[r][2] * n[2]; len += o[r] * o[r]; }
                len = std::max(sqrt(len), 1e-9);
                u &= 0xC0000000;
                for (int r = 0; r < 3; r++) u |= ((uint32_t)(int)nearbyint(std::clamp(o[r] / len, -1.0, 1.0) * 511) & 1023) << (10 * r);
                memcpy(p + it->second.second, &u, 4);
            }
            for (const char* nm : {"_i0", "_i1"})
                for (int c = 0, n = O.width(s, nm, false); c < n; c++) {
                    uint8_t& i = p[s.at.at(nm).second + c];
                    i = i < np ? J[i] : 0;
                }
        }
        std::vector<uint16_t> u(used.begin(), used.end());
        if (u.size() <= s.skin) {
            uint64_t lp = O.q(s.a + 0x20);
            for (size_t i = 0; i < u.size(); i++) wr<uint16_t>(d, lp + 2 * i, u[i]);
        } else grow.push_back({s.a + 0x20, u});
        wr<uint16_t>(d, s.a + 0x58, u.size());
    }

    // El esqueleto del jugador.
    Pool po{al(O.sec[0].pos + O.sec[0].size, 8), {}, {}};
    std::set<uint64_t> mine;
    auto point = [&](uint64_t at, uint64_t to) { wr<uint64_t>(d, at, to); mine.insert(at); };
    const uint64_t bs = L.q(L.sk + 0x10), bones = po.put(&L.d[bs], 0x58 * L.nb);
    for (uint32_t i = 0; i < L.nb; i++) {
        uint64_t a = bones + 0x58 * i;
        for (int k = 8; k < 0x20; k += 8) need(!L.q(bs + 0x58 * i + k), tr_ui("datos de hueso", "bone data"));
        po.p(a, po.text(L.names[i]));
        auto s = pal_s.find(i), r = pal_r.find(i);
        wr<int16_t>(po.b, a - po.base + 0x24, s == pal_s.end() ? -1 : s->second);
        wr<int16_t>(po.b, a - po.base + 0x26, r == pal_r.end() ? -1 : r->second);
    }
    for (auto& g : grow) point(g.first, po.put(g.second.data(), g.second.size() * 2));
    uint64_t m2b = po.put(pal.data(), pal.size() * 2);
    std::vector<float> iv;
    for (int b : smooth) {
        Xf x = inv(L.world[b]);
        for (auto& r : x.m)
            for (double v : r) iv.push_back((float)v);
    }
    uint64_t im = po.put(iv.data(), iv.size() * 4), bd = copy_dict(L, L.q(L.sk + 8), po);
    point(O.sk + 8, bd);
    point(O.sk + 0x10, bones);
    point(O.sk + 0x18, m2b);
    point(O.sk + 0x20, im);
    for (int o = 0x28; o < 0x38; o += 8) need(!O.q(O.sk + o) && !L.q(L.sk + o), tr_ui("esqueleto", "skeleton"));
    wr<uint16_t>(d, O.sk + 0x38, L.nb);
    wr<uint16_t>(d, O.sk + 0x3A, smooth.size());
    wr<uint16_t>(d, O.sk + 0x3C, rigid.size());
    wr<uint32_t>(d, O.sk + 4, L.u4(L.sk + 4));
    point(O.fm + 8, po.text(L.str(L.q(L.fm + 8))));
    need(L.u4(0x10) == L.q(0x20) + 2 && O.u4(0x10) == O.q(0x20) + 2, tr_ui("nombre", "name"));
    uint64_t nm = po.text(L.str(L.q(0x20)));
    point(0x20, nm);
    wr<uint32_t>(d, 0x10, nm + 2);
    point(0x30, copy_dict(L, L.q(0x30), po));
    // El juego busca el material Mt_Hairs del jugador sin mirar si existe (main+0x4b8240).
    const uint64_t dm = O.q(O.fm + 0x40);
    const uint32_t nmat = O.u4(dm + 4);
    std::vector<std::string> mats;
    int hair = -1;
    for (uint32_t i = 0; i < nmat; i++) {
        mats.push_back(O.str(O.q(dm + 16 + 16 * (i + 1))));
        need(mats.back() != "Mt_Hairs", "Mt_Hairs");
        if (mats.back() == "Mt_Hair") hair = i;
    }
    need(hair >= 0, "Mt_Hair");
    mats[hair] = "Mt_Hairs";
    const uint64_t ma = O.q(O.fm + 0x38) + 0xB0 * hair;
    need(O.u4(ma) == 0x54414D46 && O.str(O.q(ma + 8)) == "Mt_Hair", "FMAT");
    point(ma + 8, po.text("Mt_Hairs"));
    need(dm + 8 + 16 * (nmat + 1ull) <= O.d.size(), tr_ui("materiales", "materials"));
    uint64_t nd = po.put(&O.d[dm], 8 + 16 * (nmat + 1));
    auto nodes = trie(mats);
    for (uint32_t k = 0; k <= nmat; k++) {
        uint64_t o = nd + 8 + 16 * k;
        wr<uint32_t>(po.b, o - po.base, nodes[k].bit);
        wr<uint16_t>(po.b, o - po.base + 4, nodes[k].l);
        wr<uint16_t>(po.b, o - po.base + 6, nodes[k].r);
        po.p(o + 8, po.text(k ? mats[k - 1] : ""));
        if (k) need(find(nodes, mats, mats[k - 1]) == (int)k - 1, tr_ui("índice de materiales", "material index"));
    }
    point(O.fm + 0x40, nd);

    Bytes out = assemble(O, d, po, mine);
    const Model N(out); // que se pueda leer, y con los huesos del jugador
    need(N.names == L.names && N.par == L.par && N.shapes.size() == O.shapes.size(), tr_ui("resultado", "result"));
    return out;
}

Bytes hide(const Bytes& model) {
    const Model m(model);
    Bytes d = model;
    for (auto& s : m.shapes)
        for (uint32_t l = 0; l < s.nmesh; l++) {
            uint64_t me = m.q(s.a + 0x18) + 0x38 * l;
            uint32_t f = m.u4(me + 0x28), w = f == 0 ? 1 : f == 1 ? 2 : 4;
            uint64_t p = m.P + m.u4(me + 0x20), n = (uint64_t)m.u4(me + 0x2C) * w;
            need(p <= m.rlt && n <= m.rlt - p, tr_ui("triángulos", "triangles"));
            memset(d.data() + p, 0, n);
        }
    return d;
}

bool inside(Bytes& d) {
    const Model m(d);
    bool any = false;
    for (auto& s : m.shapes)
        for (uint32_t l = 0; l < s.nmesh; l++) {
            const uint64_t me = m.q(s.a + 0x18) + 0x38ull * l;
            const uint32_t f = m.u4(me + 0x28), w = f == 0 ? 1 : f == 1 ? 2 : 4, n = m.u4(me + 0x2C), base = m.u4(me + 0x30);
            const uint64_t p = m.P + m.u4(me + 0x20);
            need(p <= m.rlt && (uint64_t)n * w <= m.rlt - p, tr_ui("triángulos", "triangles"));
            auto at = [&](uint32_t i) -> uint64_t { return w == 1 ? d[p + i] : w == 2 ? rd<uint16_t>(d, p + 2ull * i) : rd<uint32_t>(d, p + 4ull * i); };
            uint64_t lo = ~0ull, hi = 0;
            for (uint32_t i = 0; i < n; i++) lo = std::min(lo, at(i)), hi = std::max(hi, at(i));
            if (!n || hi + base < s.n) continue;
            any = true;
            if (lo >= base && hi < s.n) { wr<uint32_t>(d, me + 0x30, 0); continue; } // ya la traían sumada
            for (uint32_t i = 0; i < n; i += 3) {
                bool out = false;
                for (uint32_t k = i; k < std::min(n, i + 3); k++) out = out || at(k) + base >= s.n;
                if (out) memset(&d[p + (uint64_t)i * w], 0, (uint64_t)(std::min(n, i + 3) - i) * w);
            }
            if (base >= s.n) wr<uint32_t>(d, me + 0x30, 0);
        }
    return any;
}

Bytes weights(const Bytes& model, const Bytes& like) {
    const Model m(model), L(like);
    Bytes d = model;
    auto material = [](const Model& x, const Shape& s) { return x.str(x.q(x.q(x.fm + 0x40) + 16 + 16 * (x.u2(s.a + 0x52) + 1ull))); };
    for (auto& s : m.shapes) {
        if (s.nsk <= 4 || s.at.count("_w1") || s.at.count("_i1") || !s.at.count("_w0") || !s.at.count("_b0")) continue;
        // El material no mira los binormales (ninguna malla del juego con él los trae): ese sitio sirve para los pesos.
        bool seen = false, uses = false;
        for (auto& o : L.shapes)
            if (material(L, o) == material(m, s)) { seen = true; uses = uses || o.at.count("_b0"); }
        if (!seen || uses) continue;
        const uint64_t A = m.q(s.v + 8), D = m.q(s.v + 0x10);
        const uint32_t na = rd<uint8_t>(d, s.v + 0x4C), nb = rd<uint8_t>(d, s.v + 0x4D);
        std::vector<std::string> names;
        for (uint32_t j = 0; j < na; j++) names.push_back(m.str(m.q(A + 16 * j)));
        const uint32_t k = std::find(names.begin(), names.end(), "_b0") - names.begin(), buf = m.u2(A + 16 * k + 14);
        uint64_t at = s.base, size = 0;
        uint32_t stride = 0;
        for (uint32_t i = 0; i <= buf && i < nb; i++) {
            at = al(at + size, 8);
            size = m.u4(m.q(s.v + 0x30) + 16 * i);
            stride = m.u4(m.q(s.v + 0x38) + 16 * i);
        }
        uint32_t with = 0;
        for (uint32_t j = 0; j < na; j++) with += m.u2(A + 16 * j + 14) == buf;
        static const char tag[] = "\3\0_w1";
        auto w = std::search(d.begin(), d.begin() + m.P, tag, tag + 6); // con su cero final
        if (stride != 4 || with != 1 || w == d.begin() + m.P || size != 4ull * s.n || at + size > m.rlt) continue;
        const uint64_t text = w - d.begin();
        names[k] = "_w1";
        const auto nodes = trie(names);
        memset(&d[at], 0, size);
        wr<uint64_t>(d, A + 16 * k, text);
        wr<uint16_t>(d, A + 16 * k + 8, 0x0B01); // cuatro pesos de un byte
        for (uint32_t i = 0; i <= na; i++) {
            wr<uint32_t>(d, D + 8 + 16 * i, nodes[i].bit);
            wr<uint16_t>(d, D + 12 + 16 * i, nodes[i].l);
            wr<uint16_t>(d, D + 14 + 16 * i, nodes[i].r);
        }
        wr<uint64_t>(d, D + 16 + 16 * (k + 1), text);
        for (uint32_t i = 0; i < na; i++) need(find(nodes, names, names[i]) == (int)i, tr_ui("atributos", "attributes"));
    }
    return d;
}

bool keep_dressed(Bytes& d) {
    // MaterialNameList de Player_Adult en EquipmentUserParam.
    static const std::set<std::string> kClothes = {"Mt_Angin", "Mt_Angin_Acs", "Mt_Angin_Acs_AlphaMask", "Mt_Boots", "Mt_Boots_Far", "Mt_Boots_Far_AlphaMask", "Mt_Boots_Metal", "Mt_Feather", "Mt_Glove",
                                                   "Mt_Glove_Metal", "Mt_Inner", "Mt_Leater_Upper", "Mt_Leather_Upper_Metal", "Mt_Vest"};
    const Model m(d);
    const uint64_t dm = m.q(m.fm + 0x40), fmat = m.q(m.fm + 0x38);
    const uint32_t n = m.u4(dm + 4);
    need(n && n < 256 && dm + 24 + 16ull * n <= d.size() && fmat + 0xB0ull * n <= d.size(), tr_ui("materiales", "materials"));
    std::vector<std::string> mats;
    for (uint32_t i = 0; i < n; i++) mats.push_back(m.str(m.q(dm + 16 + 16 * (i + 1))));
    std::set<uint32_t> used;
    for (auto& s : m.shapes) used.insert(m.u2(s.a + 0x52));
    if (used.empty() || std::any_of(used.begin(), used.end(), [&](uint32_t i) { return i >= n || !kClothes.count(mats[i]); })) return false;
    std::vector<uint32_t> spare;
    for (uint32_t i = 0; i < n; i++) if (!kClothes.count(mats[i]) && mats[i] != "Mt_Hairs") spare.push_back(i);
    std::stable_sort(spare.begin(), spare.end(), [&](uint32_t a, uint32_t b) { return (mats[a] == "Mt_Teeth") > (mats[b] == "Mt_Teeth"); });
    if (spare.size() < used.size()) return false;
    size_t k = 0;
    for (uint32_t i : used) {
        const uint32_t j = spare[k++];
        const uint64_t a = m.q(dm + 16 + 16 * (i + 1)), b = m.q(dm + 16 + 16 * (j + 1));
        need(m.q(fmat + 0xB0 * i + 8) == a && m.q(fmat + 0xB0 * j + 8) == b, "FMAT");
        std::swap(mats[i], mats[j]);
        for (auto [at, v] : {std::pair<uint32_t, uint64_t>{i, b}, {j, a}}) {
            wr<uint64_t>(d, fmat + 0xB0 * at + 8, v);
            wr<uint64_t>(d, dm + 16 + 16 * (at + 1), v);
        }
    }
    const auto nodes = trie(mats);
    for (uint32_t i = 0; i <= n; i++) {
        wr<uint32_t>(d, dm + 8 + 16 * i, nodes[i].bit);
        wr<uint16_t>(d, dm + 12 + 16 * i, nodes[i].l);
        wr<uint16_t>(d, dm + 14 + 16 * i, nodes[i].r);
    }
    for (uint32_t i = 0; i < n; i++) need(find(nodes, mats, mats[i]) == (int)i, tr_ui("índice de materiales", "material index"));
    return true;
}

std::vector<std::string> strings(const Bytes& model) {
    const Model m(model);
    std::vector<std::string> v;
    static const char tag[] = "_STR";
    auto it = std::search(model.begin() + m.fm, model.end(), tag, tag + 4);
    need(it != model.end(), "_STR");
    uint64_t st = it - model.begin(), a = st + 20;
    for (uint32_t n = m.u4(st + 16) + 5, k = 0; k < n && a < m.P; k++) {
        uint32_t l = m.u2(a);
        if (a + 2 + l > model.size()) break;
        v.push_back(m.str(a));
        a += (2 + l + 1 + 1) & ~1ull;
    }
    return v;
}
} // namespace fres
