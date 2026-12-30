/* The in-game menu's rows, steps and text (o2n/livemenu.h). */
#include "o2n/livemenu.h"

#include <string.h>

#include "o2n/util.h"

/* Adds the row of option's group, once. */
static uint32_t row_add(const O2nGameInfo *gi, uint8_t rows[O2N_MENU_ROWS], uint32_t n,
                        uint32_t option)
{
    const char *name = gi->option[option].name;
    for (uint32_t r = 0; r < n; r++) {
        if (o2n_option_same_group(gi->option[rows[r]].name, name)) {
            return n;
        }
    }
    for (uint32_t k = 0; k < gi->option_count && n < O2N_MENU_ROWS; k++) {
        if (o2n_option_same_group(gi->option[k].name, name)) {
            rows[n++] = (uint8_t)k;
            break;
        }
    }
    return n;
}

static void rows_sort(const O2nGameInfo *gi, uint8_t *rows, uint32_t from, uint32_t to);

uint32_t o2n_menu_rows(const O2nGameInfo *gi, uint8_t rows[O2N_MENU_ROWS], uint32_t *live)
{
    uint32_t n = 0;
    for (uint32_t q = 0; q < gi->quality_n; q++) {
        for (uint32_t i = 0; i < gi->quality[q].n; i++) {
            n = row_add(gi, rows, n, gi->quality[q].opt[i]);
        }
    }
    /* Live options no quality chooses (frame generation). */
    for (uint32_t i = 0; gi->quality_n && i < gi->live_n; i++) {
        n = row_add(gi, rows, n, gi->live[i].opt - 1u);
    }
    const uint32_t mods = n;
    if (live) {
        *live = n;
    }
    for (uint32_t i = 0; i < gi->mod_n; i++) {
        n = row_add(gi, rows, n, gi->mod[i].opt - 1u);
    }
    rows_sort(gi, rows, 0, mods);
    rows_sort(gi, rows, mods, n);
    return n;
}

int o2n_menu_quality(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    for (uint32_t q = 0; q < gi->quality_n; q++) {
        uint32_t i = 0;
        while (i < gi->quality[q].n && o2n_option_on(gi, cfg, gi->quality[q].opt[i], NULL)) {
            i++;
        }
        if (i == gi->quality[q].n) {
            return (int)q;
        }
    }
    return -1;
}

bool o2n_menu_choose(const O2nGameInfo *gi, O2nConfig *cfg, uint32_t option)
{
    if (option >= gi->option_count) {
        return false;
    }
    bool ok = true;
    for (uint32_t k = 0; k < gi->option_count; k++) {
        if (o2n_option_same_group(gi->option[k].name, gi->option[option].name)) {
            ok &= o2n_config_set_option(cfg, gi->option[k].name, k == option);
        }
    }
    return ok;
}

bool o2n_menu_set_quality(const O2nGameInfo *gi, O2nConfig *cfg, uint32_t q)
{
    bool ok = q < gi->quality_n;
    for (uint32_t i = 0; ok && i < gi->quality[q].n; i++) {
        ok = o2n_menu_choose(gi, cfg, gi->quality[q].opt[i]);
    }
    return ok;
}

/* The choice before or after row's own (dir -1, 1), kept at the ends. */
static bool row_move(const O2nGameInfo *gi, O2nConfig *cfg, uint32_t first, int dir)
{
    int before = -1, on = -1, after = -1;
    for (uint32_t k = 0; k < gi->option_count; k++) {
        if (!o2n_option_same_group(gi->option[k].name, gi->option[first].name)) {
            continue;
        }
        if (o2n_option_on(gi, cfg, k, NULL)) {
            on = (int)k;
        } else if (on < 0) {
            before = (int)k;
        } else if (after < 0) {
            after = (int)k;
        }
    }
    int to = on < 0 ? (int)first : dir < 0 ? before : after;
    return to >= 0 && o2n_menu_choose(gi, cfg, (uint32_t)to);
}

int o2n_menu_step(O2nMenu *m, const O2nGameInfo *gi, O2nConfig *cfg, uint64_t buttons,
                  uint64_t now_ms)
{
    uint8_t rows[O2N_MENU_ROWS];
    const uint32_t n = o2n_menu_rows(gi, rows, NULL) + 1u;
    const uint64_t both = O2N_MENU_PLUS | O2N_MENU_MINUS;
    const bool combo = (buttons & both) == both, edge = combo && !m->combo;
    uint64_t press = buttons & ~m->last;
    const uint64_t dirs = O2N_MENU_LEFT | O2N_MENU_UP | O2N_MENU_RIGHT | O2N_MENU_DOWN;
    /* A second press needs both let go. */
    m->combo = combo || (m->combo && (buttons & both));
    m->last = buttons;
    if (m->closing && !buttons) {
        m->closing = false;
    }
    if (!m->open) {
        if (!edge || n < 2u) {
            return O2N_MENU_NOTHING;
        }
        m->open = true;
        m->closing = false;
        m->sel = m->sel < n ? m->sel : 0;
        m->moved_ms = now_ms;
        return O2N_MENU_REDRAW;
    }
    if (edge || (press & O2N_MENU_B)) {
        m->open = false;
        m->closing = true;
        return O2N_MENU_REDRAW;
    }
    if (press & dirs) {
        m->moved_ms = now_ms + O2N_MENU_REPEAT_MS; /* the first repeat waits twice as long */
    } else if ((buttons & dirs) && now_ms >= m->moved_ms + O2N_MENU_REPEAT_MS) {
        press |= buttons & dirs;
        m->moved_ms = now_ms;
    }
    if (press & O2N_MENU_UP) {
        m->sel = (m->sel + n - 1u) % n;
        return O2N_MENU_REDRAW;
    }
    if (press & O2N_MENU_DOWN) {
        m->sel = (m->sel + 1u) % n;
        return O2N_MENU_REDRAW;
    }
    const int dir = press & O2N_MENU_LEFT ? -1 : press & O2N_MENU_RIGHT ? 1 : 0;
    if (!dir) {
        return O2N_MENU_NOTHING;
    }
    if (m->sel) {
        return row_move(gi, cfg, rows[m->sel - 1u], dir) ? O2N_MENU_CHANGED : O2N_MENU_NOTHING;
    }
    const int q = o2n_menu_quality(gi, cfg);
    const int to = q < 0 ? (dir < 0 ? 0 : (int)gi->quality_n - 1) : q + dir;
    if (to < 0 || to >= (int)gi->quality_n) {
        return O2N_MENU_NOTHING;
    }
    return o2n_menu_set_quality(gi, cfg, (uint32_t)to) ? O2N_MENU_CHANGED : O2N_MENU_NOTHING;
}

/* 547x308 with half the pixels worked out (as many as 420x308 take, about),
   547x308, 640x360, 704x396, 768x432, 896x504 and all of 1024x576, and their pixels in thousands. */
static const struct {
    uint32_t bits, kpx;
} k_auto[O2N_AUTO_STEPS] = {{0x3f0888cfu, 129}, {0x3f0888cfu, 168}, {0x3f200000u, 230}, {0x3f300000u, 279}, {0x3f400000u, 332}, {0x3f600000u, 452}, {0x3f800000u, 590}};
#define AUTO_TOP_LOW0 5u /* steps without a.low */

#define AUTO_LAG 12u         /* a frame's time is known some frames after its present */
#define AUTO_LOOK 90u        /* frames looked at before a step up */
#define AUTO_OVER_US 31500u  /* a frame that takes this long misses 30 a second */
#define AUTO_FIT_US 28500u   /* what the next step may be expected to take */
#define AUTO_RISE_US 26500u  /* the same with a.low, for a steady 30 */
#define AUTO_FAR_US 38000u   /* with a.low: this long, and to the lowest step at once */
#define AUTO_WAIT_MIN 90u
#define AUTO_WAIT_MAX 1800u

uint32_t o2n_auto_res(O2nAutoRes *a, uint32_t gpu_us)
{
    if (!a->wait) {
        a->wait = AUTO_WAIT_MIN;
    }
    a->since += a->since < UINT32_MAX;
    if (a->skip) {
        a->skip--;
        return k_auto[a->step].bits;
    }
    /* A load's single long frame says nothing of the scene. */
    a->sum_us += gpu_us < 100000u ? gpu_us : 100000u;
    a->n++;
    a->over = gpu_us > AUTO_OVER_US ? a->over + 1u : 0;
    uint32_t to = a->step;
    const bool far = a->low && a->over >= 3 && gpu_us > AUTO_FAR_US;
    if ((a->over >= 6 || far) && a->step > a->low) {
        to = far ? a->low : a->step - 1u;
        /* A step up that did not last: longer until the next try. */
        a->wait = a->since < 600u ? a->wait * 2u : AUTO_WAIT_MIN;
        a->wait = a->wait < AUTO_WAIT_MAX ? a->wait : AUTO_WAIT_MAX;
    } else if (a->n >= AUTO_LOOK) {
        const uint32_t avg = a->sum_us / a->n;
        /* Half of a frame's time goes with its pixels. */
        if (a->step + 1u < (a->low ? O2N_AUTO_STEPS : AUTO_TOP_LOW0) && a->since >= a->wait &&
            avg / 2u + (uint32_t)((uint64_t)avg * k_auto[a->step + 1u].kpx / k_auto[a->step].kpx / 2u) <
                (a->low ? AUTO_RISE_US : AUTO_FIT_US)) {
            to++;
            a->since = 0;
        }
        a->n = a->sum_us = 0;
    }
    if (to != a->step) {
        a->step = to;
        a->skip = AUTO_LAG;
        a->n = a->sum_us = a->over = 0;
    }
    return k_auto[a->step].bits;
}

#define WHOLE_FIT_US 17500u /* all the pixels may take up to twice this */
#define WHOLE_OVER_US 30000u

bool o2n_whole_fits(O2nWholeFit *w, uint32_t gpu_us)
{
    if (!w->wait) {
        w->wait = AUTO_LOOK / 2u;
    }
    w->since += w->since < UINT32_MAX;
    if (w->skip) {
        w->skip--;
        return w->whole;
    }
    bool to = w->whole;
    if (w->whole) {
        w->over = gpu_us > WHOLE_OVER_US ? w->over + 1u : 0;
        if (w->over >= 3u) {
            to = false;
            w->wait = w->since < 600u ? w->wait * 2u : AUTO_LOOK / 2u;
            w->wait = w->wait < AUTO_WAIT_MAX ? w->wait : AUTO_WAIT_MAX;
        }
    } else {
        w->sum_us += gpu_us < 100000u ? gpu_us : 100000u;
        if (++w->n >= AUTO_LOOK / 3u) {
            to = w->sum_us / w->n < WHOLE_FIT_US && w->since >= w->wait;
            w->n = w->sum_us = 0;
        }
    }
    if (to != w->whole) {
        w->whole = to;
        w->skip = AUTO_LAG;
        w->n = w->sum_us = w->over = w->since = 0;
    }
    return w->whole;
}

static bool scale_on(const O2nGameInfo *gi, const O2nConfig *cfg, uint32_t value)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == O2N_LIVE_SCALE && gi->live[i].value == value) {
            return !cfg || o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL);
        }
    }
    return false;
}

bool o2n_menu_auto(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_AUTO) || o2n_menu_rise(gi, cfg) != 0;
}

uint32_t o2n_menu_rise(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_RISE_640) ? 2u : scale_on(gi, cfg, O2N_LIVE_RISE) ? 1u : 0;
}

bool o2n_menu_half(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_HALF);
}

bool o2n_menu_half_full(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_HALF_FULL);
}

bool o2n_menu_may_half(const O2nGameInfo *gi)
{
    return scale_on(gi, NULL, O2N_LIVE_AUTO) || scale_on(gi, NULL, O2N_LIVE_HALF) ||
           scale_on(gi, NULL, O2N_LIVE_HALF_FULL);
}

void o2n_menu_words(const O2nGameInfo *gi, const O2nConfig *cfg, volatile uint32_t *page)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL)) {
            if (gi->live[i].off == O2N_LIVE_SCALE &&
                (gi->live[i].value == O2N_LIVE_AUTO || gi->live[i].value == O2N_LIVE_RISE ||
                 gi->live[i].value == O2N_LIVE_RISE_640)) {
                /* Never the mark itself: the game would draw nothing. */
                const uint32_t now = page[O2N_LIVE_SCALE / 4u];
                if (now < k_auto[0].bits || now > k_auto[O2N_AUTO_STEPS - 1u].bits) {
                    __atomic_store_n(&page[O2N_LIVE_SCALE / 4u], k_auto[0].bits, __ATOMIC_RELEASE);
                }
                continue;
            }
            if (gi->live[i].off == O2N_LIVE_SCALE && gi->live[i].value == O2N_LIVE_HALF) {
                __atomic_store_n(&page[O2N_LIVE_SCALE / 4u], k_auto[0].bits, __ATOMIC_RELEASE);
                continue;
            }
            if (gi->live[i].off == O2N_LIVE_SCALE && gi->live[i].value == O2N_LIVE_HALF_FULL) {
                __atomic_store_n(&page[O2N_LIVE_SCALE / 4u], 0x3f800000u, __ATOMIC_RELEASE);
                continue;
            }
            __atomic_store_n(&page[gi->live[i].off / 4u], gi->live[i].value, __ATOMIC_RELEASE);
        }
    }
}

static bool smooth_on(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == O2N_LIVE_SMOOTH && gi->live[i].value &&
            o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL)) {
            return true;
        }
    }
    return false;
}

static bool in_group(const char *option, const char *group)
{
    const size_t n = strlen(group);
    return strncmp(option, group, n) == 0 && option[n] == ':';
}

/* The part that names option's group, and its place there; false: none. */
static bool part_of(const O2nGameInfo *gi, const char *option, uint32_t *part, uint32_t *at)
{
    for (uint32_t p = 0; p < gi->menu_part_n; p++) {
        for (uint32_t i = 0; i < gi->menu_part[p].n; i++) {
            if (in_group(option, gi->menu_part[p].group[i])) {
                *part = p;
                *at = i;
                return true;
            }
        }
    }
    return false;
}

/* rows[from..to) in the parts' order; the ones no part names stay behind. */
static void rows_sort(const O2nGameInfo *gi, uint8_t *rows, uint32_t from, uint32_t to)
{
    uint32_t key[O2N_MENU_ROWS] = {0};
    for (uint32_t r = from; r < to; r++) {
        uint32_t p = O2N_MENU_PART_MAX, i = r;
        part_of(gi, gi->option[rows[r]].name, &p, &i);
        const uint32_t k = p * 256u + i;
        const uint8_t row = rows[r];
        uint32_t j = r;
        for (; j > from && key[j - 1u] > k; j--) {
            key[j] = key[j - 1u];
            rows[j] = rows[j - 1u];
        }
        key[j] = k;
        rows[j] = row;
    }
}

bool gd_spanish;
static const struct { const char *es, *en, *legacy; } menu_words[] = {
    {"Resolución", "Resolution", NULL},
    {"Rápida", "Fast", NULL},
    {"Automática", "Auto", NULL},
    {"640x360 o más", "640x360+", NULL},
    {"546x307 o más", "546x307+", NULL},
    {"1024 Rápida", "1024 Fast", NULL},
    {"1024 Completa", "1024 Full", NULL},
    {"Objetos", "Object draw distance", "Objects"},
    {"Árboles", "Tree draw distance", "Trees"},
    {"Cerca", "Short", "Near"},
    {"Media", "Medium", NULL},
    {"Lejos", "Long", "Far"},
    {"Máxima", "Max", NULL},
    {"Plantas", "Plant density", "Plants"},

    {"Sombra de hojas", "Leaf shadows", NULL},
    {"No", "Off", NULL},
    {"Sí", "On", NULL},
    {"Fluidez", "Frame generation", "Smoothing"},
    {"Baja", "Low", NULL},
    {"Calidad", "Quality", NULL},
    {"Alta", "High", NULL},
    {"Extrema", "Extreme", NULL},
    {"Tope de Fluidez", "Frame rate limit", "Smoothing cap"},
    {"Nitidez", "Sharpness", NULL},
    {"Plantas lejanas", "Distant plants", NULL},
    {"Completas", "Full", NULL},
    {"Simples", "Reduced", "Simple"},
    {"Mínimas", "Minimal", NULL},
    {"Imagen", "Display", "Picture"},
    {"Paisaje", "Environment", "Scenery"},
    {"Rendimiento", "Performance", NULL},
    {"Medio", "Balanced", NULL},
    {"Extremo", "Extreme", NULL},
    {"Personaje", "Character", NULL},
    {"Modelo", "Model", NULL},
    {"Texturas", "Textures", NULL},
    {"Suelo", "Ground detail", "Ground"},
    {"Nítido", "Enhanced", "Sharp"},
    {"Dock", "Docked", NULL},
    {"Personal", "Custom", NULL},
    {"al reabrir el juego", "Restart required", "Restart game"},
};
static const char *gd_word(const char *word, size_t len)
{
    for (size_t i = 0; i < sizeof(menu_words)/sizeof(menu_words[0]); ++i) {
        const char *old = menu_words[i].legacy;
        if (old && strlen(old) == len && !memcmp(old, word, len))
            return gd_spanish ? menu_words[i].es : menu_words[i].en;
        const char *src = gd_spanish ? menu_words[i].en : menu_words[i].es;
        if (strlen(src) == len && !memcmp(src, word, len))
            return gd_spanish ? menu_words[i].es : menu_words[i].en;
    }
    return NULL;
}

static O2nMenuItem *item_add(O2nMenuView *v, const char *name, size_t len, const char *value)
{
    static O2nMenuItem none;
    O2nMenuItem *t = v->n < O2N_MENU_ITEMS ? &v->item[v->n++] : &none;
    memset(t, 0, sizeof(*t));
    const char *key = gd_word(name, len);
    const char *val = gd_word(value, strlen(value));
    if (key) { name = key; len = strlen(key); }
    if (val) value = val;
    memcpy(t->name, name, len < sizeof(t->name) ? len : sizeof(t->name) - 1u);
    o2n_strlcpy(t->value, value, sizeof(t->value));
    return t;
}

void o2n_menu_view(const O2nMenu *m, const O2nGameInfo *gi, const O2nConfig *cfg, uint32_t fps10,
                   uint32_t shown10, O2nMenuView *v)
{
    uint8_t rows[O2N_MENU_ROWS];
    uint32_t live = 0, part = UINT32_MAX;
    const uint32_t n = o2n_menu_rows(gi, rows, &live);
    v->n = v->sel = 0;
    v->dock = m->dock;
    if (shown10) { /* frame generation: what the display got while the menu was shut */
        o2n_snprintf(v->fps, sizeof(v->fps), gd_spanish ? "%u reales / %u FPS" : "%u base / %u FPS", (fps10 + 5u) / 10u,
                     (shown10 + 5u) / 10u);
    } else {
        o2n_snprintf(v->fps, sizeof(v->fps), gd_spanish ? "%u,%u FPS" : "%u.%u FPS", fps10 / 10u, fps10 % 10u);
    }
    const int q = o2n_menu_quality(gi, cfg);
    O2nMenuItem *t = item_add(v, gd_spanish ? "Calidad" : "Preset", gd_spanish ? 7 : 6, q < 0 ? "Custom" : gi->quality[q].name);
    t->less = q != 0;
    t->more = q + 1 < (int)gi->quality_n;
    for (uint32_t r = 0; r < n; r++) {
        uint32_t p = O2N_MENU_PART_MAX, at = 0;
        const char *label = gi->option[rows[r]].label, *value = "?", *selected = "";
        part_of(gi, gi->option[rows[r]].name, &p, &at);
        if (p != part && p < gi->menu_part_n) {
            const char *title = gi->menu_part[p].title;
            item_add(v, title, strlen(title), r >= live ? "Restart game" : "")->head = true;
        }
        part = p;
        bool less = false, more = false, on = false;
        for (uint32_t k = 0; k < gi->option_count; k++) {
            if (!o2n_option_same_group(gi->option[k].name, gi->option[rows[r]].name)) {
                continue;
            }
            if (o2n_option_on(gi, cfg, k, NULL)) {
                const char *c = strstr(gi->option[k].label, ": ");
                value = c ? c + 2 : gi->option[k].label;
                selected = gi->option[k].name;
                on = true;
            } else if (on) {
                more = true;
            } else {
                less = true;
            }
        }
        const char *c = strstr(label, ": ");
        if (m->sel == r + 1u) {
            v->sel = v->n;
        }
        t = item_add(v, label, c ? (size_t)(c - label) : strlen(label), value);
        /* Density and draw distance share English values but use different Spanish forms. */
        if (!strncmp(selected, "pla:", 4)) {
            static const struct { const char *id, *es, *en; } density[] = {
                {"pocas", "Pocas", "Low"}, {"medias", "Medias", "Medium"},
                {"muchas", "Muchas", "High"}, {"todas", "Todas", "Max"}
            };
            for (size_t i = 0; i < sizeof(density) / sizeof(density[0]); ++i) {
                if (strcmp(selected + 4, density[i].id)) continue;
                o2n_strlcpy(t->value, gd_spanish ? density[i].es : density[i].en, sizeof(t->value));
                break;
            }
        }
        if (!gd_spanish && !strncmp(selected, "tope:", 5))
            o2n_snprintf(t->value, sizeof(t->value), "%s FPS", value);
        t->less = less;
        t->more = more;
        /* The limit of a made picture's rate says nothing while none is made. */
        for (uint32_t i = 0; i < gi->live_n; i++) {
            if (gi->live[i].off == O2N_LIVE_SMOOTH_CAP &&
                o2n_option_same_group(gi->option[gi->live[i].opt - 1u].name, gi->option[rows[r]].name)) {
                t->dim = !smooth_on(gi, cfg);
            }
        }
    }
}

enum { SAVE_LIVE = 1, SAVE_MODS = 2 };

static size_t save_rows(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz,
                        int what)
{
    uint8_t rows[O2N_MENU_ROWS];
    uint32_t live = 0;
    const uint32_t n = o2n_menu_rows(gi, rows, &live);
    size_t w = 0;
    out[0] = 0;
    for (uint32_t r = what & SAVE_LIVE ? 0 : live; r < (what & SAVE_MODS ? n : live); r++) {
        for (uint32_t k = 0; k < gi->option_count; k++) {
            const size_t len = strlen(gi->option[k].name);
            if (o2n_option_same_group(gi->option[k].name, gi->option[rows[r]].name) &&
                o2n_option_on(gi, cfg, k, NULL) && w + len + 2 <= outsz) {
                memcpy(out + w, gi->option[k].name, len);
                w += len;
                out[w++] = '\n';
                out[w] = 0;
            }
        }
    }
    return w;
}

size_t o2n_menu_save_text(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz)
{
    return save_rows(gi, cfg, out, outsz, SAVE_LIVE | SAVE_MODS);
}

size_t o2n_menu_save_live(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz)
{
    return save_rows(gi, cfg, out, outsz, SAVE_LIVE);
}

size_t o2n_menu_save_mods(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz)
{
    return save_rows(gi, cfg, out, outsz, SAVE_MODS);
}

static bool load_rows(const O2nGameInfo *gi, O2nConfig *cfg, const char *text, bool mods)
{
    uint8_t rows[O2N_MENU_ROWS];
    uint32_t n = 0;
    const uint32_t all = o2n_menu_rows(gi, rows, &n);
    n = mods ? all : n;
    bool any = false;
    while (*text) {
        const size_t len = strcspn(text, "\r\n");
        for (uint32_t k = 0; k < gi->option_count; k++) {
            if (strlen(gi->option[k].name) != len || strncmp(gi->option[k].name, text, len)) {
                continue;
            }
            for (uint32_t r = 0; r < n; r++) {
                if (o2n_option_same_group(gi->option[k].name, gi->option[rows[r]].name)) {
                    any |= o2n_menu_choose(gi, cfg, k);
                }
            }
        }
        text += len;
        text += strspn(text, "\r\n");
    }
    return any;
}

bool o2n_menu_load_text(const O2nGameInfo *gi, O2nConfig *cfg, const char *text)
{
    return load_rows(gi, cfg, text, true);
}

bool o2n_menu_load_live(const O2nGameInfo *gi, O2nConfig *cfg, const char *text)
{
    return load_rows(gi, cfg, text, false);
}
