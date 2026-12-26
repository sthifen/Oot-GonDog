/* The in-game menu's rows, steps and text (o2n/livemenu.h). */
#include "o2n/livemenu.h"

#include <string.h>

#include "o2n/util.h"

uint32_t o2n_menu_rows(const O2nGameInfo *gi, uint8_t rows[O2N_MENU_ROWS])
{
    uint32_t n = 0;
    for (uint32_t q = 0; q < gi->quality_n; q++) {
        for (uint32_t i = 0; i < gi->quality[q].n; i++) {
            const char *name = gi->option[gi->quality[q].opt[i]].name;
            uint32_t r = 0;
            while (r < n && !o2n_option_same_group(gi->option[rows[r]].name, name)) {
                r++;
            }
            if (r < n || n >= O2N_MENU_ROWS) {
                continue;
            }
            for (uint32_t k = 0; k < gi->option_count; k++) {
                if (o2n_option_same_group(gi->option[k].name, name)) {
                    rows[n++] = (uint8_t)k;
                    break;
                }
            }
        }
    }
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
    const uint32_t n = o2n_menu_rows(gi, rows) + 1u;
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

void o2n_menu_words(const O2nGameInfo *gi, const O2nConfig *cfg, volatile uint32_t *page)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (o2n_option_on(gi, cfg, gi->live[i].opt - 1u, NULL)) {
            __atomic_store_n(&page[gi->live[i].off / 4u], gi->live[i].value, __ATOMIC_RELEASE);
        }
    }
}

/* s from UTF-8 (Spanish letters) to code page 437, at most cap - 1 bytes. */
static void to_437(char *out, size_t cap, const char *s, size_t len)
{
    static const struct {
        uint8_t u, c;
    } k[] = {{0xA1, 0xA0}, {0xA9, 0x82}, {0xAD, 0xA1}, {0xB3, 0xA2}, {0xBA, 0xA3},
             {0xB1, 0xA4}, {0x91, 0xA5}, {0x89, 0x90}, {0x81, 'A'}, {0x8D, 'I'}, {0x93, 'O'}, {0x9A, 'U'}};
    size_t n = 0;
    for (size_t i = 0; i < len && n + 1 < cap; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == 0xC3 && i + 1 < len) {
            c = '?';
            for (uint32_t j = 0; j < sizeof(k) / sizeof(k[0]); j++) {
                if (k[j].u == (uint8_t)s[i + 1]) {
                    c = k[j].c;
                }
            }
            i++;
        }
        out[n++] = (char)c;
    }
    out[n] = 0;
}

/* " <name>      < <value> >", filled with spaces. */
static void row_text(char out[O2N_MENU_COLS + 1], const char *name, size_t name_len,
                     const char *value, bool less, bool more)
{
    char a[20], b[18];
    to_437(a, sizeof(a), name, name_len);
    to_437(b, sizeof(b), value, strlen(value));
    memset(out, ' ', O2N_MENU_COLS);
    out[O2N_MENU_COLS] = 0;
    memcpy(out + 1, a, strlen(a));
    if (less) {
        out[19] = '<';
    }
    memcpy(out + 20, b, strlen(b));
    if (more) {
        out[37] = '>';
    }
}

uint32_t o2n_menu_text(const O2nMenu *m, const O2nGameInfo *gi, const O2nConfig *cfg,
                       uint32_t fps10, char out[O2N_MENU_LINES][O2N_MENU_COLS + 1], uint32_t *sel)
{
    uint8_t rows[O2N_MENU_ROWS];
    const uint32_t n = o2n_menu_rows(gi, rows);
    uint32_t l = 0;
    char t[24];
    o2n_snprintf(t, sizeof(t), "%u.%u FPS", fps10 / 10u, fps10 % 10u);
    row_text(out[l++], "GRÁFICOS", strlen("GRÁFICOS"), t, false, false);
    row_text(out[l++], "", 0, "", false, false);
    *sel = l + m->sel + (m->sel ? 1u : 0u);
    const int q = o2n_menu_quality(gi, cfg);
    row_text(out[l++], "Calidad", 7, q < 0 ? "Personal" : gi->quality[q].name, q != 0,
             q + 1 < (int)gi->quality_n);
    row_text(out[l++], "", 0, "", false, false);
    for (uint32_t r = 0; r < n; r++) {
        const char *value = "?", *label = gi->option[rows[r]].label;
        bool less = false, more = false, on = false;
        for (uint32_t k = 0; k < gi->option_count; k++) {
            if (!o2n_option_same_group(gi->option[k].name, gi->option[rows[r]].name)) {
                continue;
            }
            if (o2n_option_on(gi, cfg, k, NULL)) {
                const char *c = strstr(gi->option[k].label, ": ");
                value = c ? c + 2 : gi->option[k].label;
                on = true;
            } else if (on) {
                more = true;
            } else {
                less = true;
            }
        }
        const char *c = strstr(label, ": ");
        row_text(out[l++], label, c ? (size_t)(c - label) : strlen(label), value, less, more);
    }
    row_text(out[l++], "B: cerrar", 9, "", false, false);
    return l;
}

size_t o2n_menu_save_text(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz)
{
    uint8_t rows[O2N_MENU_ROWS];
    const uint32_t n = o2n_menu_rows(gi, rows);
    size_t w = 0;
    out[0] = 0;
    for (uint32_t r = 0; r < n; r++) {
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

bool o2n_menu_load_text(const O2nGameInfo *gi, O2nConfig *cfg, const char *text)
{
    uint8_t rows[O2N_MENU_ROWS];
    const uint32_t n = o2n_menu_rows(gi, rows);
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
