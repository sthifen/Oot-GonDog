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

/* option is of the row that hides or shows the others. */
static bool is_all(const O2nGameInfo *gi, uint32_t option)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == O2N_LIVE_ALL) {
            return o2n_option_same_group(gi->option[gi->live[i].opt - 1u].name, gi->option[option].name);
        }
    }
    return false;
}

uint32_t o2n_menu_shown(const O2nGameInfo *gi, const O2nConfig *cfg, uint8_t rows[O2N_MENU_ROWS],
                        uint32_t *live)
{
    uint32_t mods = 0, n = o2n_menu_rows(gi, rows, &mods), w = 0, l = 0;
    int all = -1;
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == O2N_LIVE_ALL && o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL)) {
            all = gi->live[i].value != 0;
        }
    }
    for (uint32_t r = 0; r < n; r++) {
        if (all < 0 || is_all(gi, rows[r]) || (r < mods) == (all != 0)) {
            rows[w++] = rows[r];
            l += r < mods;
        }
    }
    if (live) {
        *live = l;
    }
    return w;
}

uint32_t o2n_menu_nearest(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    uint32_t best = 0, most = 0;
    for (uint32_t q = 0; q < gi->quality_n; q++) {
        uint32_t same = 0;
        for (uint32_t i = 0; i < gi->quality[q].n; i++) {
            same += o2n_option_on(gi, cfg, gi->quality[q].opt[i], NULL);
        }
        if (same > most) {
            most = same;
            best = q;
        }
    }
    return best;
}

/* The marked row's choices are for the eye to weigh: what the picture's size
   and the zone pick by themselves waits, so that the meter sees the choice alone. */
static bool row_fixed(const O2nGameInfo *gi, uint32_t option)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == O2N_LIVE_SCALE &&
            o2n_option_same_group(gi->option[gi->live[i].opt - 1u].name, gi->option[option].name)) {
            return false;
        }
    }
    return true;
}

void o2n_meter_frame(O2nMenuMeter *k, uint32_t gpu_us)
{
    if (!gpu_us || gpu_us >= 100000u) {
        return;
    }
    if (k->skip) {
        k->skip--;
        return;
    }
    if (k->n >= 4u * O2N_METER_LOOK) { /* the last few seconds */
        k->sum_us -= k->sum_us / k->n;
        k->n--;
    }
    k->sum_us += gpu_us;
    k->n++;
}

void o2n_meter_change(O2nMenuMeter *k)
{
    if (k->n >= O2N_METER_FEW) { /* else several choices in a row: against the one before them all */
        k->before_us = (uint32_t)(k->sum_us / k->n);
    }
    k->sum_us = k->n = 0;
    k->skip = O2N_METER_SKIP;
}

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
    uint32_t live = 0;
    const uint32_t n = o2n_menu_shown(gi, cfg, rows, &live) + 1u;
    m->sel = m->sel < n ? m->sel : 0;
    m->fixed = m->open && m->sel && m->sel <= live && row_fixed(gi, rows[m->sel - 1u]);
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
        const uint32_t row = rows[m->sel - 1u];
        return !row_move(gi, cfg, row, dir) ? O2N_MENU_NOTHING :
               m->sel > live || is_all(gi, row) ? O2N_MENU_KEPT : O2N_MENU_CHANGED;
    }
    const int q = o2n_menu_quality(gi, cfg);
    const int to = q < 0 ? (int)o2n_menu_nearest(gi, cfg) : q + dir;
    if (to < 0 || to >= (int)gi->quality_n) {
        return O2N_MENU_NOTHING;
    }
    return o2n_menu_set_quality(gi, cfg, (uint32_t)to) ? O2N_MENU_CHANGED : O2N_MENU_NOTHING;
}

/* 544x306, not 547x308: with half the pixels an odd width left bright dots in
   fixed columns of the ground (prueba163). */
#define HALF_BITS 0x3f080000u
/* That with half the pixels worked out (as many as 420x308 take, about),
   547x308, 640x360, 704x396, 768x432, 896x504 and all of 1024x576, and their pixels in thousands. */
static const struct {
    uint32_t bits, kpx;
} k_auto[O2N_AUTO_STEPS] = {{HALF_BITS, 129}, {0x3f0888cfu, 168}, {0x3f200000u, 230}, {0x3f300000u, 279}, {0x3f400000u, 332}, {0x3f600000u, 452}, {0x3f800000u, 590}};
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

#define LEAN_MOST 2.5f        /* lej:minimas */
#define LEAN_OVER_US 31000u   /* before the 3D's size goes down (AUTO_OVER_US) */
#define LEAN_SPARE_US 27500u  /* a step is some 0.2 ms: far from the other side */
#define LEAN_NEAR_US 34500u       /* the near plants too: 30 a second is out of reach */
#define LEAN_NEAR_SPARE_US 30000u /* and they come back first */
#define LEAN_LOOK 15u         /* frames looked at before leaves come back */

float o2n_auto_lean(O2nAutoLean *a, uint32_t gpu_us, bool aim)
{
    const float unit = LEAN_MOST / (float)O2N_LEAN_STEPS;
    const uint32_t most = aim ? O2N_LEAN_AIM : O2N_LEAN_NEAR;
    const bool near = a->step >= O2N_LEAN_STEPS;
    if (a->step > most) { /* no longer aiming: back in half a second */
        a->step = a->step - most > 3u ? a->step - 3u : most;
        a->skip = 1;
        a->n = a->sum_us = a->over = 0;
        return (float)a->step * unit;
    }
    if (a->skip) {
        a->skip--;
        return (float)a->step * unit;
    }
    a->sum_us += gpu_us < 100000u ? gpu_us : 100000u;
    a->n++;
    a->over = gpu_us > (near && !aim ? LEAN_NEAR_US : LEAN_OVER_US) ? a->over + 1u : 0;
    if (a->over >= 3u) {
        if (a->step < most) {
            const uint32_t by = aim ? 4u : 1u;
            a->step = a->step + by < most ? a->step + by : most;
            a->skip = 2; /* all of them in some three seconds at 20 a second */
        }
        a->n = a->sum_us = 0;
        a->over = 2; /* the next long frame counts at once */
    } else if (a->n >= LEAN_LOOK) {
        if (a->step && a->sum_us / a->n < (a->step > O2N_LEAN_STEPS ? LEAN_NEAR_SPARE_US : LEAN_SPARE_US)) {
            a->step--;
        }
        a->n = a->sum_us = 0;
    }
    return (float)a->step * unit;
}

/* 1024x576, 960x540, 896x504, 832x468, 768x432, 704x396, 640x360, 544x306. */
static const struct {
    uint32_t bits, kpx;
} k_hold[O2N_HOLD_STEPS] = {{0x3f800000u, 590}, {0x3f700000u, 518}, {0x3f600000u, 452},
                            {0x3f500000u, 389}, {0x3f400000u, 332}, {0x3f300000u, 279},
                            {0x3f200000u, 230},
                            {HALF_BITS, 166}};
#define HOLD_OVER_US 46500u /* with the 3 ms between frames: 20 a second */
#define HOLD_FAR_US 53000u  /* this long: two steps at once */
#define HOLD_FIT_US 43500u  /* what the next size up may be expected to take */

uint32_t o2n_hold_res(O2nHoldRes *h, uint32_t gpu_us)
{
    if (!h->wait) {
        h->wait = AUTO_WAIT_MIN;
    }
    h->since += h->since < UINT32_MAX;
    if (h->skip) {
        h->skip--;
        return k_hold[h->down].bits;
    }
    const uint32_t us = gpu_us < 100000u ? gpu_us : 100000u;
    h->sum_us += us;
    h->n++;
    h->over = us > HOLD_OVER_US ? h->over + 1u : 0;
    h->far = us > HOLD_FAR_US ? h->far + 1u : 0;
    uint32_t to = h->down;
    if (h->over >= 3u && h->down + 1u < O2N_HOLD_STEPS) {
        to += h->far >= 3u ? 2u : 1u;
        to = to < O2N_HOLD_STEPS ? to : O2N_HOLD_STEPS - 1u;
        /* A step up that did not last: longer until the next try. */
        h->wait = h->since < 600u ? h->wait * 2u : AUTO_WAIT_MIN;
        h->wait = h->wait < AUTO_WAIT_MAX ? h->wait : AUTO_WAIT_MAX;
    } else if (h->n >= AUTO_LOOK / 2u) {
        const uint32_t avg = h->sum_us / h->n;
        if (h->down && h->since >= h->wait &&
            avg / 2u + (uint32_t)((uint64_t)avg * k_hold[h->down - 1u].kpx / k_hold[h->down].kpx / 2u) <
                HOLD_FIT_US) {
            to--;
            h->since = 0;
        }
        h->n = h->sum_us = 0;
    }
    if (to != h->down) {
        h->down = to;
        h->skip = AUTO_LAG;
        h->n = h->sum_us = h->over = h->far = 0;
    }
    return k_hold[h->down].bits;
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

bool o2n_menu_zone(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return gi->zone_n && scale_on(gi, cfg, O2N_LIVE_ZONE);
}

void o2n_zone_config(const O2nGameInfo *gi, const O2nConfig *cfg, uint32_t level, O2nConfig *at)
{
    *at = *cfg;
    for (uint32_t i = 0; level < gi->zone_n && i < gi->zone[level].n; i++) {
        o2n_menu_choose(gi, at, gi->zone[level].opt[i]);
    }
}

#define ZONE_SPARE_US 2500u  /* the level above is to stay this far from the time that led here */
#define ZONE_STEP_US 1800u   /* a level that keeps the size */
#define ZONE_LOOK 45u
#define ZONE_HARD_LOOK 60u   /* whole kinds of plants go only after two seconds short of time */
#define ZONE_HARD_WAIT 900u  /* and stay away for half a minute */

/* The next level down that changes anything; l when there is none. */
static uint32_t zone_down(const O2nZone *z, uint32_t l, uint32_t last)
{
    for (uint32_t k = l + 1u; k <= last; k++) {
        if (!(z->dull >> k & 1u)) {
            return k;
        }
    }
    return l;
}

uint32_t o2n_zone_level(O2nZone *z, const O2nGameInfo *gi, uint32_t gpu_us)
{
    const uint32_t last = gi->zone_n - 1u;
    if (!z->begun) {
        const uint32_t dull = z->dull;
        memset(z, 0, sizeof(*z));
        z->dull = dull;
        z->begun = true;
        z->level = last / 2u;
        z->wait = AUTO_WAIT_MIN;
    }
    z->since += z->since < UINT32_MAX;
    if (z->skip) {
        z->skip--;
        return z->level;
    }
    if (gpu_us > 100000u) {
        return z->level; /* a load's frame says nothing of the scene */
    }
    z->sum_us += gpu_us;
    z->n++;
    const uint32_t limit = gi->zone[zone_down(z, z->level, last)].over_us;
    z->over = gpu_us > limit ? z->over + 1u : 0;
    z->high = gpu_us > limit ? z->high + 1u : z->high > 3u ? z->high - 3u : 0;
    uint32_t to = z->level;
    if (z->over >= 4u && to < last) {
        const uint32_t by = gpu_us > 42000u ? 4u : gpu_us > 34500u ? 2u : 1u;
        for (uint32_t i = 0; i < by; i++) {
            const uint32_t next = zone_down(z, to, last);
            if (next == to || gpu_us <= gi->zone[next].over_us) {
                break;
            }
            if (gi->zone[next].hard && (i || z->high < ZONE_HARD_LOOK)) {
                break;
            }
            to = next;
        }
        if (to != z->level) {
            /* A level up that did not last: longer until the next try. */
            z->wait = z->since < 600u ? z->wait * 2u : AUTO_WAIT_MIN;
            z->wait = z->wait < AUTO_WAIT_MAX ? z->wait : AUTO_WAIT_MAX;
        }
    } else if (z->n >= ZONE_LOOK) {
        const uint32_t avg = (uint32_t)(z->sum_us / z->n);
        while (to && (z->dull >> to & 1u)) {
            to--; /* the same picture */
        }
        const uint32_t at = to;
        if (to) {
            const uint64_t w = gi->zone[to].width, u = gi->zone[to - 1u].width;
            const uint32_t next = avg / 2u + (uint32_t)(avg / 2u * (u * u) / (w * w)) + (u == w ? ZONE_STEP_US : 0);
            const bool hard = gi->zone[to].hard;
            if (next + ZONE_SPARE_US + (hard ? 1500u : 0) < gi->zone[to].over_us &&
                z->since >= (hard && z->wait < ZONE_HARD_WAIT ? ZONE_HARD_WAIT : z->wait)) {
                to--;
                z->since = 0;
            }
        }
        if (to == at) {
            to = z->level;
        }
        z->n = 0;
        z->sum_us = 0;
    }
    if (to != z->level) {
        z->level = to;
        z->skip = AUTO_LAG;
        z->n = z->over = z->high = 0;
        z->sum_us = 0;
    }
    return z->level;
}

bool o2n_menu_auto(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_AUTO) || o2n_menu_rise(gi, cfg) != 0;
}

uint32_t o2n_menu_rise(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_RISE_640) ? 2u : scale_on(gi, cfg, O2N_LIVE_RISE) ? 1u : 0;
}

bool o2n_menu_hold(const O2nGameInfo *gi, const O2nConfig *cfg)
{
    return scale_on(gi, cfg, O2N_LIVE_HOLD);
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
           scale_on(gi, NULL, O2N_LIVE_HALF_FULL) || scale_on(gi, NULL, O2N_LIVE_HOLD);
}

void o2n_menu_words(const O2nGameInfo *gi, const O2nConfig *cfg, volatile uint32_t *page)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL)) {
            if (gi->live[i].off == O2N_LIVE_SCALE &&
                (gi->live[i].value == O2N_LIVE_AUTO || gi->live[i].value == O2N_LIVE_RISE ||
                 gi->live[i].value == O2N_LIVE_RISE_640 || gi->live[i].value == O2N_LIVE_ZONE)) {
                /* Never the mark itself: the game would draw nothing. */
                const uint32_t now = page[O2N_LIVE_SCALE / 4u];
                if (now < k_auto[0].bits || now > k_auto[O2N_AUTO_STEPS - 1u].bits) {
                    __atomic_store_n(&page[O2N_LIVE_SCALE / 4u], k_auto[0].bits, __ATOMIC_RELEASE);
                }
                continue;
            }
            if (gi->live[i].off == O2N_LIVE_SCALE && gi->live[i].value == O2N_LIVE_HOLD) {
                const uint32_t now = page[O2N_LIVE_SCALE / 4u];
                if (now < k_hold[O2N_HOLD_STEPS - 1u].bits || now > k_hold[0].bits) {
                    __atomic_store_n(&page[O2N_LIVE_SCALE / 4u], k_hold[0].bits, __ATOMIC_RELEASE);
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
        const uint32_t k = is_all(gi, rows[r]) ? 0 : p * 256u + i + 1u;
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
    {"Ajustes finos", "Fine settings", NULL},
    {"Cerrados", "Hidden", NULL},
    {"Abiertos", "Shown", NULL},
    {"Según la zona", "By area", NULL},
    {"Estable 20", "Steady 20", NULL},
    {"Mínima", "Shortest", NULL},
    {"Portátil", "Handheld", NULL},
    {"Hojas y pasto", "Leaves and grass", NULL},
    {"Completo", "All", NULL},
    {"Menos", "Fewer", NULL},
    {"Mitad", "Half", NULL},
    {"Niebla", "Fog", NULL},
    {"Poca", "Light", NULL},
    {"Nítida", "Sharp", NULL},
    {"Reconstruida", "Rebuilt", NULL},
    {"Mínimo", "Minimum", NULL},
    {"Aventura", "Adventure", NULL},
    {"Tele", "TV", NULL},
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

/* The hint line of a group or a quality, or "". */
static const char *hint_of(const O2nGameInfo *gi, const char *name, size_t len)
{
    for (uint32_t i = 0; i < gi->hint_n; i++) {
        if (strlen(gi->hint[i].of) == len && !strncmp(gi->hint[i].of, name, len)) {
            return gi->hint[i].text;
        }
    }
    return "";
}

/* What a frame takes the GPU, and what the last choice did to it. */
static void cost_line(const O2nMenuMeter *k, O2nMenuView *v)
{
    const uint32_t now = k->n ? (uint32_t)((k->sum_us / k->n + 50u) / 100u) : 0;
    v->good = 0;
    if (k->n < (k->before_us ? O2N_METER_LOOK : O2N_METER_FEW)) {
        o2n_strlcpy(v->cost, k->before_us ? "Midiendo el cambio... quédate quieto" : "Midiendo...", sizeof(v->cost));
        return;
    }
    if (!k->before_us) {
        o2n_snprintf(v->cost, sizeof(v->cost), "La GPU tarda %u,%u ms por cuadro (30 FPS = 33)", now / 10u, now % 10u);
        return;
    }
    const int d = (int)((k->before_us + 50u) / 100u) - (int)now;
    const uint32_t a = (uint32_t)(d < 0 ? -d : d);
    if (a < 3u) { /* under what a still scene wanders by itself */
        o2n_snprintf(v->cost, sizeof(v->cost), "%u,%u ms: igual que antes del cambio", now / 10u, now % 10u);
        return;
    }
    v->good = d > 0 ? 1 : -1;
    o2n_snprintf(v->cost, sizeof(v->cost), "%u,%u ms: el cambio %s %u,%u ms", now / 10u, now % 10u,
                 d > 0 ? "ahorra" : "cuesta", a / 10u, a % 10u);
}

void o2n_menu_view(const O2nMenu *m, const O2nGameInfo *gi, const O2nConfig *cfg, uint32_t fps10,
                   uint32_t shown10, const O2nMenuMeter *k, O2nMenuView *v)
{
    uint8_t rows[O2N_MENU_ROWS];
    uint32_t live = 0, part = UINT32_MAX;
    const uint32_t n = o2n_menu_shown(gi, cfg, rows, &live);
    v->n = v->sel = 0;
    v->dock = m->dock;
    v->hint[0] = v->cost[0] = 0;
    v->good = 0;
    if (gi->hint_n && k) {
        cost_line(k, v);
    }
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
    if (!m->sel && gi->hint_n) {
        if (q < 0) {
            o2n_snprintf(v->hint, sizeof(v->hint), "Tu propia mezcla. Con las flechas vuelves a %s.",
                         gi->quality[o2n_menu_nearest(gi, cfg)].name);
        } else {
            o2n_strlcpy(v->hint, hint_of(gi, gi->quality[q].name, strlen(gi->quality[q].name)), sizeof(v->hint));
        }
    }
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
            const char *name = gi->option[rows[r]].name;
            v->sel = v->n;
            o2n_strlcpy(v->hint, hint_of(gi, name, strcspn(name, ":")), sizeof(v->hint));
            if (r >= live || is_all(gi, rows[r])) {
                v->cost[0] = 0; /* nothing to measure */
                v->good = 0;
            }
        }
        t = item_add(v, label, c ? (size_t)(c - label) : strlen(label), value);
        /* Density and draw distance share English values but use different Spanish forms. */
        if (!strncmp(selected, "pla:", 4)) {
            static const struct { const char *id, *es, *en; } density[] = {
                {"ninguna", "Ninguna", "None"}, {"pocas", "Pocas", "Low"}, {"medias", "Medias", "Medium"},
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
