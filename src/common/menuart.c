/* The in-game menu's picture (o2n/menuart.h). */
#include "o2n/menuart.h"

#include <string.h>

#define N O2N_MENU_ART

/* menuart.bin, little endian, everything at a multiple of 4: the paper as
   palette indexes and runs of alpha, the marked row's glow, three fonts. */
typedef struct {
    char magic[8];
    uint32_t n, runs, mark_w, mark_h, mark_x, mark_up, glyphs[3];
    uint32_t pal, idx, alpha, mark;
    struct {
        uint32_t table, px;
    } font[3];
} Art;
typedef struct {
    uint32_t code, at;
    uint8_t w, h;
    int8_t x, y;       /* from the pen on the baseline */
    uint16_t adv, pad; /* sixteenths of a pixel */
} Glyph;

enum { REGULAR, BOLD, SMALL };
#define INK 0x3E2412u
#define RED 0x802216u
#define FAINT 0x785430u
#define GREEN 0x2F5A1Eu
#define ARROW_L 0x2190u
#define ARROW_R 0x2192u
#define DIAMOND 0x25C6u

typedef struct {
    uint32_t *px;
    const uint8_t *b;
    const Art *a;
} Pen;

static uint32_t mix(uint32_t d, uint32_t rgb, uint32_t a)
{
    const uint32_t s[3] = {rgb >> 16 & 255u, rgb >> 8 & 255u, rgb & 255u};
    uint32_t out = 0;
    for (uint32_t i = 0; i < 3; i++) {
        const uint32_t v = (d >> 8 * i & 255u) * (255u - a) + s[i] * a;
        out |= (v + 127u) / 255u << 8 * i;
    }
    const uint32_t da = d >> 24;
    return out | (a + (da * (255u - a) + 127u) / 255u) << 24;
}

static const Glyph *glyph(const Pen *p, uint32_t f, uint32_t code)
{
    const Glyph *g = (const Glyph *)(p->b + p->a->font[f].table);
    for (uint32_t i = 0; i < p->a->glyphs[f]; i++) {
        if (g[i].code == code) {
            return &g[i];
        }
    }
    return g; /* the space */
}

static void put(const Pen *p, uint32_t f, const Glyph *g, int x, int y, uint32_t rgb, uint32_t alpha)
{
    const uint8_t *s = p->b + p->a->font[f].px + g->at;
    for (int j = 0; j < g->h; j++) {
        for (int i = 0; i < g->w; i++) {
            const int dx = x + g->x + i, dy = y + g->y + j;
            const uint32_t a = s[j * g->w + i] * alpha / 255u;
            if (a && dx >= 0 && dy >= 0 && dx < (int)N && dy < (int)N) {
                p->px[dy * (int)N + dx] = mix(p->px[dy * (int)N + dx], rgb, a);
            }
        }
    }
}

static uint32_t next(const char **s)
{
    const uint8_t *c = (const uint8_t *)*s;
    if (c[0] >= 0xC0u && c[0] < 0xE0u && (c[1] & 0xC0u) == 0x80u) {
        *s += 2;
        return (c[0] & 31u) << 6 | (c[1] & 63u);
    }
    *s += 1;
    return c[0];
}

static int width(const Pen *p, uint32_t f, const char *s)
{
    uint32_t w = 0;
    while (*s) {
        w += glyph(p, f, next(&s))->adv;
    }
    return (int)(w / 16u);
}

/* part: 0 from x, 1 around it, 2 up to it. y: the baseline. */
static void text(const Pen *p, uint32_t f, int x, int y, const char *s, uint32_t rgb, uint32_t alpha,
                 int part)
{
    uint32_t at = (uint32_t)(x - width(p, f, s) * part / 2) * 16u;
    while (*s) {
        const Glyph *g = glyph(p, f, next(&s));
        put(p, f, g, (int)((at + 8u) / 16u), y, rgb, alpha);
        at += g->adv;
    }
}

static void line(const Pen *p, int x0, int x1, int y, uint32_t rgb, uint32_t a)
{
    for (int x = x0; x < x1; x++) {
        p->px[y * (int)N + x] = mix(p->px[y * (int)N + x], rgb, a);
    }
}

static void paper(const Pen *p)
{
    const uint8_t *pal = p->b + p->a->pal, *idx = p->b + p->a->idx, *run = p->b + p->a->alpha;
    uint32_t c[256], at = 0;
    for (uint32_t i = 0; i < 256; i++) {
        c[i] = pal[i * 3] | (uint32_t)pal[i * 3 + 1] << 8 | (uint32_t)pal[i * 3 + 2] << 16;
    }
    for (uint32_t r = 0; r < p->a->runs; r++, run += 3) {
        const uint32_t n = run[0] | (uint32_t)run[1] << 8, a = (uint32_t)run[2] << 24;
        for (uint32_t i = 0; i < n && at < N * N; i++, at++) {
            p->px[at] = a ? c[idx[at]] | a : 0;
        }
    }
}

static void mark(const Pen *p, int y)
{
    const uint8_t *s = p->b + p->a->mark;
    for (uint32_t j = 0; j < p->a->mark_h; j++) {
        uint32_t *d = p->px + (size_t)(y - (int)p->a->mark_up + (int)j) * N + p->a->mark_x;
        for (uint32_t i = 0; i < p->a->mark_w; i++, s += 4) {
            uint32_t v = 0;
            for (uint32_t k = 0; k < 4; k++) {
                const uint32_t o = s[k] + ((d[i] >> 8 * k & 255u) * (255u - s[3]) + 127u) / 255u;
                v |= (o < 255u ? o : 255u) << 8 * k;
            }
            d[i] = v;
        }
    }
}

#define LEFT 94
#define RIGHT ((int)N - 94)
#define VALUE 512
#define TOP 134 /* the first row's middle */

bool o2n_menu_draw(uint32_t *px, const void *art, size_t size, const O2nMenuView *v)
{
    const Pen pen = {px, art, art}, *p = &pen;
    if (size < sizeof(Art) || memcmp(pen.a->magic, "O2NMENU1", 8) || pen.a->n != N) {
        return false;
    }
    paper(p);
    extern bool gd_spanish;
    if (!gd_spanish) {
        /* English UI. The original parchment includes fixed title and button text. */
        for (int y = 58; y <= 101; ++y) {
            const int dy = y < 80 ? 80-y : y-80;
            const int left = 245+dy, right = (int)N-left;
            line(p,left,right,y,INK,255);
            line(p,left+2,right-2,y,0x762917u,255);
            if (dy == 19) line(p,left+4,right-4,y,0xE6C995u,245);
        }
        text(p,BOLD,352,86,"Graphics",0xFFE3A8u,255,1);
        put(p,BOLD,glyph(p,BOLD,DIAMOND),276,85,0xE6C995u,255);
        put(p,BOLD,glyph(p,BOLD,DIAMOND),418,85,0xE6C995u,255);
        for (int y = 624; y <= 645; ++y)
            for (int x = 302; x <= 433; ++x)
                p->px[y*N+x] = p->px[(622 - (y%8))*N+x];
        text(p,REGULAR,306,641,"Save & close",INK,255,0);
    }
    text(p, BOLD, LEFT - 8, 91, v->dock ? (gd_spanish ? "Dock" : "Docked") : gd_spanish ? "Portátil" : "Handheld", RED, 255, 0);
    text(p, BOLD, RIGHT + 8, 91, v->fps, INK, 255, 2);
    /* The rows share the height there is: fewer of them stand further apart. */
    uint32_t heads = 0;
    for (uint32_t i = 0; i < v->n; i++) {
        heads += v->item[i].head;
    }
    const bool foot = v->hint[0] || v->cost[0];
    int step = v->n > heads ? (int)(((foot ? 428u : 500u) - heads * 34u) / (v->n - heads)) : 0;
    const bool few = foot && v->n < 9u; /* room for bigger words */
    const int most = few ? 44 : 34;
    step = step > most ? most : step;
    int y = TOP;
    for (uint32_t i = 0; i < v->n; i++) {
        const O2nMenuItem *t = &v->item[i];
        if (t->head) {
            y += 4;
            const int half = width(p, BOLD, t->name) / 2, mid = (int)N / 2;
            text(p, BOLD, mid, y + 7, t->name, INK, 255, 1);
            const int note = t->value[0] ? width(p, SMALL, t->value) + 9 : 0;
            for (int s = 0; s < 2; s++) {
                const int a = s ? mid + half + 26 : LEFT, b = s ? RIGHT - note : mid - half - 26;
                line(p, a, b, y, INK, 170);
                put(p, BOLD, glyph(p, BOLD, DIAMOND), (s ? mid + half + 17 : mid - half - 17) - 5, y + 6, RED, 235);
            }
            if (t->value[0]) {
                text(p, SMALL, RIGHT, y + 4, t->value, FAINT, 255, 2);
            }
            y += 30;
            continue;
        }
        const bool on = i == v->sel;
        const uint32_t f = on || !i ? BOLD : REGULAR, a = t->dim && !on ? 120u : 255u;
        if (on) {
            mark(p, y);
        } else {
            const int from = LEFT + width(p, f, t->name) + 9;
            for (int x = from + (7 - from % 7) % 7; x < 402; x += 7) {
                line(p, x, x + 2, y + 6, INK, a / 3u);
            }
        }
        text(p, f, LEFT, y + 7, t->name, INK, a, 0);
        text(p, BOLD, VALUE, y + 7, t->value, on ? 0x5C160Cu : RED, a, 1);
        if (t->less) {
            put(p, BOLD, glyph(p, BOLD, ARROW_L), VALUE - 95, y + 7, INK, a);
        }
        if (t->more) {
            put(p, BOLD, glyph(p, BOLD, ARROW_R), VALUE + 84, y + 7, INK, a);
        }
        y += step;
    }
    if (foot) {
        const int at = few ? 404 : TOP + 424, gap = few ? 42 : 21;
        const uint32_t f = few ? REGULAR : SMALL;
        line(p, LEFT, RIGHT, at, INK, 110);
        text(p, f, (int)N / 2, at + gap, v->hint, INK, 255, 1);
        text(p, f, (int)N / 2, at + gap + (few ? 36 : 23), v->cost, v->good > 0 ? GREEN : v->good < 0 ? RED : FAINT, 255, 1);
    }
    return true;
}
