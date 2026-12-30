/* Per-mode profiles: the settings of the console's profile at boot, and the
   live switch when the console is docked, taken out or put on a charger
   (o2n/modeprof.h). */
#include "o2n/modeprof.h"

#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "o2n/gd_language.h"
#include "o2n/gfx.h"
#include "o2n/ipc.h"
#include "o2n/log.h"
#include "o2n/modeplan.h"
#include "o2n/upscale.h"
#include "o2n/util.h"

/* The console's charger (psm, as sys-clk's Board::GetProfile reads it):
   O2N_CHARGER_*, or -1 while unknown (psm not open, or a call failed). The
   supervisor reads it about once a second (o2n_modeprof_charger_tick); the
   graphics service thread reads the word. */
static int g_charger = -1;
static bool g_psm_open;
static Result g_psm_rc; /* psmInitialize's result, logged by o2n_modeprof_log_boot */

static const char *charger_text(int c)
{
    switch (c) {
    case O2N_CHARGER_NONE:
        return "no charger";
    case O2N_CHARGER_ENOUGH_POWER:
        return "official charger (enough power)";
    case O2N_CHARGER_LOW_POWER:
        return "USB charger (low power)";
    case O2N_CHARGER_NOT_SUPPORTED:
        return "charger with no supported USB-PD mode";
    default:
        return "charger unknown";
    }
}

static bool any_section(const O2nConfig *cfg)
{
    for (uint32_t m = 0; m < O2N_MODE_COUNT; m++) {
        if (o2n_config_mode_has(cfg, m)) {
            return true;
        }
    }
    return false;
}

/* "[handheld_charging_usb] over [handheld] over the base settings": the
   sections of mode's chain that set anything. */
static void chain_text(const O2nConfig *cfg, uint32_t mode, char *out, size_t outsz)
{
    size_t n = 0;
    out[0] = 0;
    for (int m = (int)mode; m >= 0; m = o2n_mode_parent((uint32_t)m)) {
        if (o2n_config_mode_has(cfg, (uint32_t)m) && n < outsz) {
            int w = snprintf(out + n, outsz - n, "[%s] over ", o2n_mode_name((uint32_t)m));
            n = w > 0 ? n + (size_t)w : n;
        }
    }
    if (n < outsz) {
        snprintf(out + n, outsz - n, "the base settings");
    }
}

uint32_t o2n_modeprof_boot(const O2nConfig *base, O2nConfig *out)
{
    /* The launcher's applet is still open: libnx keeps the mode am gave it. */
    AppletOperationMode op = appletGetOperationMode();
    int opm = op == AppletOperationMode_Console ? 1 : 0;
    o2n_ipc_seed_real_operation_mode(opm);
    /* psm, while sm is open (boot closes it before the game): the session
       stays for the charger polls. Only with sections to switch between. */
    if (any_section(base)) {
        g_psm_rc = psmInitialize();
        g_psm_open = R_SUCCEEDED(g_psm_rc);
    }
    PsmChargerType ct;
    if (g_psm_open && R_SUCCEEDED(psmGetChargerType(&ct))) {
        __atomic_store_n(&g_charger, (int)ct, __ATOMIC_RELEASE);
    }
    uint32_t mode = o2n_mode_profile(opm, __atomic_load_n(&g_charger, __ATOMIC_ACQUIRE));
    o2n_config_for_mode(base, mode, out);
    return mode;
}

void o2n_modeprof_charger_tick(void)
{
    static uint64_t last;
    if (!g_psm_open) {
        return;
    }
    uint64_t now = armGetSystemTick();
    if (last && armTicksToNs(now - last) < 1000000000ull) {
        return;
    }
    last = now;
    PsmChargerType ct;
    Result rc = psmGetChargerType(&ct);
    if (R_FAILED(rc)) {
        O2N_ERR("mode profile: psm GetChargerType failed (0x%x); charger profiles off, "
                "handheld and docked only from now on",
                rc);
        g_psm_open = false;
        __atomic_store_n(&g_charger, -1, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&g_charger, (int)ct, __ATOMIC_RELEASE);
}

void o2n_modeprof_log_boot(const O2nConfig *base, uint32_t mode)
{
    for (uint32_t i = 0; i < base->ignored_n && i < O2N_IGNORED_MAX; i++) {
        char t[256];
        o2n_config_ignored_text(base, i, t, sizeof(t));
        O2N_ERR("%s", t);
    }
    if (base->ignored_n > O2N_IGNORED_MAX) {
        O2N_ERR("%s: %u more ignored lines", O2N_SETTINGS_NAME,
                base->ignored_n - O2N_IGNORED_MAX);
    }
    if (!any_section(base)) {
        return;
    }
    if (!g_psm_open) {
        O2N_ERR("mode profile: psm did not open (0x%x): no charger profiles, handheld and "
                "docked only",
                g_psm_rc);
    }
    char chain[160];
    chain_text(base, mode, chain, sizeof(chain));
    O2N_INFO("mode profile: %s at boot (console %s, %s): %s (the settings line above is this "
             "profile's); dock and charger changes while the game runs switch profile",
             o2n_mode_name(mode), mode == O2N_MODE_DOCKED ? "docked" : "handheld",
             charger_text(__atomic_load_n(&g_charger, __ATOMIC_ACQUIRE)), chain);
}

/* --- the live switch ------------------------------------------------------- */

static struct {
    bool on; /* init ran and a section exists */
    const O2nGameInfo *gi;
    O2nConfig base;  /* the file's settings, sections and all */
    O2nConfig boot;  /* the settings the boot applied */
    O2nConfig cur;   /* what is in effect now (boot's where nothing switched) */
    uint32_t mode;   /* the profile cur is for (O2N_MODE_*) */
} g_mp;

/* Scratch of the service thread (too large for its stack together). */
static O2nConfig s_want, s_live;

void o2n_modeprof_init(const O2nGameInfo *gi, const O2nConfig *base, const O2nConfig *boot,
                       uint32_t mode)
{
    g_mp.gi = gi;
    g_mp.base = *base;
    g_mp.boot = *boot;
    g_mp.cur = *boot;
    g_mp.mode = mode;
    __atomic_store_n(&g_mp.on, any_section(base), __ATOMIC_RELEASE);
}

void o2n_modeprof_poll(void)
{
    if (!__atomic_load_n(&g_mp.on, __ATOMIC_ACQUIRE)) {
        return;
    }
    int real = o2n_ipc_real_operation_mode();
    int charger = __atomic_load_n(&g_charger, __ATOMIC_ACQUIRE);
    if (real < 0) {
        return;
    }
    uint32_t mode = o2n_mode_profile(real, charger);
    if (mode == g_mp.mode) {
        return;
    }
    const O2nGameInfo *gi = g_mp.gi;
    o2n_config_for_mode(&g_mp.base, mode, &s_want);
    o2n_config_game_defaults(&s_want, gi);
    char later[400];
    o2n_mode_live_plan(gi, &g_mp.boot, &s_want, &s_live, later, sizeof(later));
    const O2nConfig *l = &s_live, *c = &g_mp.cur;
    O2nText live;
    o2n_text_init(&live);

    /* gpu_skip */
    uint64_t kl[O2N_SKIP_KEYS], kc[O2N_SKIP_KEYS];
    uint32_t nl = o2n_mode_skip_keys(gi, l, kl, NULL);
    uint32_t nc = o2n_mode_skip_keys(gi, c, kc, NULL);
    if (nl != nc || memcmp(kl, kc, nl * sizeof(kl[0])) != 0) {
        o2n_nvn_set_skip(kl, nl);
        o2n_text_add(&live, "gpu_skip %u shader(s) (was %u)", nl, nc);
    }
    /* Option choices that switched (their gpu_skip keys above). */
    o2n_mode_option_changes(gi, c, l, &live);
    if (l->fps_limit != c->fps_limit) {
        __atomic_store_n(&g_o2n_gfx.fps_limit, l->fps_limit, __ATOMIC_RELAXED);
        if (l->fps_limit) {
            o2n_text_add(&live, "fps_limit %u", l->fps_limit);
        } else {
            o2n_text_add(&live, "fps_limit off");
        }
    }
    uint32_t pu = o2n_present_upscale(gi, l), su = o2n_scene_upscale(gi, l);
    if (pu != o2n_present_upscale(gi, c)) {
        g_o2n_gfx.upscale = pu;
        o2n_text_add(&live, "present upscaler %s", pu ? o2n_up_label(pu) : "none");
    }
    uint32_t su_was = o2n_scene_upscale(gi, c);
    if (su != su_was) {
        /* After a failure (nvn_dk.c scene_stretch_off) it stays off. */
        if (su_was && !g_o2n_gfx.scene_upscale) {
            o2n_text_add(&live, "scene upscaler stays off (it failed)");
        } else {
            g_o2n_gfx.scene_upscale = su;
            o2n_text_add(&live, "scene upscaler %s", su ? o2n_up_label(su) : "none");
        }
    }
    if (o2n_scene_live(gi)) {
        O2nSceneChoice cl, cc;
        o2n_scene_choice(gi, l, &cl);
        o2n_scene_choice(gi, c, &cc);
        if (cl.rw != cc.rw || cl.rh != cc.rh || cl.fw != cc.fw || cl.fh != cc.fh ||
            cl.dyn != cc.dyn) {
            o2n_nvn_live_retarget(cl.rw, cl.rh, cl.fw, cl.fh, cl.dyn);
            if (cl.dyn) {
                o2n_text_add(&live, "scene %ux%u, dynamic down to %ux%u", cl.rw, cl.rh, cl.fw, cl.fh);
            } else {
                o2n_text_add(&live, "scene %ux%u", cl.rw, cl.rh);
            }
        }
    }
    g_mp.cur = *l;
    g_mp.mode = mode;
    char chain[160];
    chain_text(&g_mp.base, mode, chain, sizeof(chain));
    O2N_INFO("mode profile: %s (console %s, %s): %s; live: %s; at the next start in this "
             "profile: %s",
             o2n_mode_name(mode), real == 1 ? "docked" : "handheld", charger_text(charger), chain,
             live.items ? live.t : "nothing changes", later[0] ? later : "nothing");
}

/* --- the in-game menu (o2n/livemenu.h) ------------------------------------- */

static O2nMenu g_menu;
static volatile uint32_t *g_menu_page;
static char g_menu_path[2][O2N_PATH_MAX]; /* menu.txt, and menu-dock.txt */
/* The live rows' choices in the hand (0) and in the dock (1); the mod rows,
   read at boot only, are one for both and live in menu.txt. */
static char g_side[2][(O2N_OPTION_NAME_MAX + 1) * O2N_MENU_ROWS + 1];
static uint32_t g_side_now;
/* The file's text, from the service thread to the supervisor: it is the
   supervisor's while g_menu_save is set. */
static char g_menu_text[2][(O2N_OPTION_NAME_MAX + 1) * O2N_MENU_ROWS + 1];
static bool g_menu_save, g_menu_unsaved;

static bool menu_read(uint32_t side, char *t, size_t size)
{
    FILE *f = fopen(g_menu_path[side], "r");
    if (!f) {
        return false;
    }
    size_t n = fread(t, 1, size - 1, f);
    fclose(f);
    t[n] = 0;
    return true;
}

void o2n_menu_boot(const O2nGameInfo *gi, O2nConfig *cfg, const char *game)
{
    if (!gi->quality_n) {
        return;
    }
    extern bool gd_spanish;
    FILE *lang = fopen("sdmc:/switch/gondog/language.txt", "r");
    char pref[8];
    size_t count = lang ? fread(pref, 1, sizeof(pref), lang) : 0;
    GdLanguage choice = gd_preference(pref, count);
    gd_spanish = gd_use_spanish(choice, choice == GD_AUTO && gd_system_spanish());
    if (lang) fclose(lang);
    snprintf(g_menu_path[0], sizeof(g_menu_path[0]), "%s/games/%s/menu.txt", O2N_SD_ROOT, game);
    snprintf(g_menu_path[1], sizeof(g_menu_path[1]), "%s/games/%s/menu-dock.txt", O2N_SD_ROOT, game);
    char t[sizeof(g_menu_text[0])];
    if (menu_read(0, t, sizeof(t))) {
        o2n_menu_load_text(gi, cfg, t);
    }
    o2n_menu_save_live(gi, cfg, g_side[0], sizeof(g_side[0]));
    /* No file for the dock yet: the hand's choices. */
    static O2nConfig dock;
    dock = *cfg;
    if (menu_read(1, t, sizeof(t))) {
        o2n_menu_load_live(gi, &dock, t);
    }
    o2n_menu_save_live(gi, &dock, g_side[1], sizeof(g_side[1]));
    /* The launcher's applet is still open, as in o2n_modeprof_boot. */
    g_side_now = appletGetOperationMode() == AppletOperationMode_Console ? 1u : 0u;
    if (g_side_now) {
        *cfg = dock;
    }
    g_menu.dock = g_side_now != 0;
}

static bool menu_has(const O2nGameInfo *gi, uint32_t off)
{
    for (uint32_t i = 0; i < gi->live_n; i++) {
        if (gi->live[i].off == off) {
            return true;
        }
    }
    return false;
}

static bool menu_hides(const O2nGameInfo *gi)
{
    return menu_has(gi, O2N_LIVE_HIDE);
}

/* How fast the game's world runs against the clock: each frame moves it by
   1 / the rate the profile's code left in the page. Service thread. */
static void speed_note(uint64_t now_ms)
{
    static uint64_t last, real_ms, moved_us;
    static uint32_t n, least;
    const uint32_t rate = __atomic_load_n(&g_menu_page[O2N_LIVE_RATE / 4u], __ATOMIC_RELAXED);
    const uint64_t took = now_ms - last;
    const bool first = !last;
    last = now_ms;
    if (first || !rate || rate > 60u || took > 200u) {
        return; /* a load, or no such code */
    }
    real_ms += took;
    moved_us += 1000000u / rate;
    least = !n || rate < least ? rate : least;
    if (++n >= 600u) {
        O2N_INFO("game speed: %u%% of real time over %u frames of %u ms on average; the least rate %u",
                 (unsigned)(moved_us / 10u / real_ms), n, (unsigned)(real_ms / n), least);
        n = 0;
        real_ms = moved_us = 0;
    }
}

void o2n_menu_boot_words(const O2nGameInfo *gi, const O2nConfig *cfg, volatile uint32_t *page)
{
    g_menu_page = page;
    if (gi->quality_n && o2n_menu_may_half(gi)) {
        o2n_nvn_half_can();
    }
    if (gi->quality_n && menu_has(gi, O2N_LIVE_SMOOTH)) {
        o2n_nvn_smooth_can();
    }
    o2n_menu_words(gi, cfg, page);
    o2n_nvn_set_smooth(page[O2N_LIVE_SMOOTH / 4u]);
    o2n_nvn_set_smooth_cap(page[O2N_LIVE_SMOOTH_CAP / 4u]);
    o2n_nvn_set_sharp(page[O2N_LIVE_SHARP / 4u]);
    if (gi->quality_n && menu_has(gi, O2N_LIVE_LEAN)) {
        o2n_nvn_set_lean(page[O2N_LIVE_LEAN / 4u]);
    }
    if (gi->quality_n) {
        const int q = o2n_menu_quality(gi, cfg);
        O2N_INFO("menu: plus and minus together open it; quality %s, %u live word(s)",
                 q < 0 ? "mixed" : gi->quality[q].name, gi->live_n);
    }
}

static void menu_apply(void)
{
    const O2nGameInfo *gi = g_mp.gi;
    uint64_t keys[O2N_SKIP_KEYS];
    O2nConfig *all[] = {&g_mp.base, &g_mp.boot};
    char t[sizeof(g_menu_text[0])];
    o2n_menu_save_text(gi, &g_mp.cur, t, sizeof(t));
    for (uint32_t i = 0; i < 2; i++) {
        o2n_menu_load_text(gi, all[i], t);
    }
    const uint32_t n = o2n_mode_skip_keys(gi, &g_mp.cur, keys, NULL);
    o2n_nvn_set_skip(keys, n);
    o2n_menu_words(gi, &g_mp.cur, g_menu_page);
    if (menu_hides(gi)) {
        o2n_nvn_set_hide_pieces(g_menu_page[O2N_LIVE_HIDE / 4u]);
    }
    o2n_nvn_set_smooth(g_menu_page[O2N_LIVE_SMOOTH / 4u]);
    o2n_nvn_set_smooth_cap(g_menu_page[O2N_LIVE_SMOOTH_CAP / 4u]);
    o2n_nvn_set_sharp(g_menu_page[O2N_LIVE_SHARP / 4u]);
    if (menu_has(gi, O2N_LIVE_LEAN)) {
        o2n_nvn_set_lean(g_menu_page[O2N_LIVE_LEAN / 4u]);
    }
    for (char *c = t; *c; c++) {
        *c = *c == '\n' ? ' ' : *c;
    }
    const int q = o2n_menu_quality(gi, &g_mp.cur);
    O2N_INFO("menu: quality %s: %s(%u shader(s) left out)", q < 0 ? "mixed" : gi->quality[q].name,
             t, n);
    o2n_menu_save_live(gi, &g_mp.cur, g_side[g_side_now], sizeof(g_side[0]));
    g_menu_unsaved = true;
}

/* Into the dock or out of it: that side's choices, at once. */
static bool menu_side(void)
{
    const int real = o2n_ipc_real_operation_mode();
    if (real < 0 || (uint32_t)(real == 1) == g_side_now) {
        return false;
    }
    g_side_now = real == 1;
    g_menu.dock = g_side_now != 0;
    O2N_INFO("menu: the %s choices now", g_side_now ? "dock's" : "hand's");
    o2n_menu_load_live(g_mp.gi, &g_mp.cur, g_side[g_side_now]);
    menu_apply();
    return true;
}

void o2n_menu_gpu_frame(uint32_t gpu_us)
{
    static O2nAutoRes a = {.step = 1};
    static O2nWholeFit whole;
    static uint32_t shown;
    if (!g_mp.gi || !g_mp.gi->quality_n || !g_menu_page || !gpu_us) {
        return;
    }
    if (!o2n_menu_auto(g_mp.gi, &g_mp.cur)) {
        memset(&a, 0, sizeof(a));
        a.step = 1; /* whole at the smallest size, until the times say */
        const bool full = o2n_menu_half_full(g_mp.gi, &g_mp.cur);
        const bool half = full || o2n_menu_half(g_mp.gi, &g_mp.cur);
        const bool was = whole.whole;
        if (!half) {
            memset(&whole, 0, sizeof(whole));
        } else if (o2n_whole_fits(&whole, gpu_us) != was && shown < 200u) {
            shown++;
            O2N_INFO("menu: %s after a frame of %u us", was ? "half the pixels again" :
                     "a light scene: all its pixels", gpu_us);
        }
        o2n_nvn_set_half(half && !whole.whole, full);
        if (menu_hides(g_mp.gi)) {
            o2n_nvn_set_hide_pieces(g_menu_page[O2N_LIVE_HIDE / 4u]);
        }
        return;
    }
    a.low = o2n_menu_rise(g_mp.gi, &g_mp.cur);
    a.step = a.step < a.low ? a.low : !a.low && a.step > 4u ? 4u : a.step;
    const uint32_t before = a.step, share = o2n_auto_res(&a, gpu_us);
    __atomic_store_n(&g_menu_page[O2N_LIVE_SCALE / 4u], share, __ATOMIC_RELEASE);
    o2n_nvn_set_half(!a.step, false);
    if (menu_hides(g_mp.gi)) { /* not the file's: the menu's, from the first frame */
        o2n_nvn_set_hide_pieces(g_menu_page[O2N_LIVE_HIDE / 4u]);
    }
    if (a.step != before && shown < 200u) {
        shown++;
        O2N_INFO("menu: automatic size: step %u to %u after a frame of %u us (next try up in %u frames)",
                 before, a.step, gpu_us, a.wait);
    }
}

bool o2n_menu_present(uint64_t buttons, uint64_t now_ms, bool *redraw)
{
    *redraw = false;
    if (!g_mp.gi || !g_mp.gi->quality_n || !g_menu_page) {
        return false;
    }
    speed_note(now_ms);
    const bool side = menu_side();
    const int did = o2n_menu_step(&g_menu, g_mp.gi, &g_mp.cur, buttons, now_ms);
    if (did == O2N_MENU_CHANGED) {
        menu_apply();
    }
    __atomic_store_n(&g_menu_page[O2N_LIVE_OPEN / 4u], g_menu.open || g_menu.closing ? 1u : 0u,
                     __ATOMIC_RELEASE);
    if (g_menu_unsaved && !g_menu.open && !__atomic_load_n(&g_menu_save, __ATOMIC_ACQUIRE)) {
        size_t n = strlen(g_side[0]);
        memcpy(g_menu_text[0], g_side[0], n + 1);
        o2n_menu_save_mods(g_mp.gi, &g_mp.cur, g_menu_text[0] + n, sizeof(g_menu_text[0]) - n);
        memcpy(g_menu_text[1], g_side[1], sizeof(g_side[1]));
        g_menu_unsaved = false;
        __atomic_store_n(&g_menu_save, true, __ATOMIC_RELEASE);
    }
    *redraw = side || did != O2N_MENU_NOTHING;
    return g_menu.open;
}

void o2n_menu_now(uint32_t fps10, uint32_t shown10, O2nMenuView *v)
{
    o2n_menu_view(&g_menu, g_mp.gi, &g_mp.cur, fps10, shown10, v);
}

void o2n_menu_save_tick(void)
{
    if (!__atomic_load_n(&g_menu_save, __ATOMIC_ACQUIRE)) {
        return;
    }
    for (uint32_t i = 0; i < 2; i++) {
        FILE *f = fopen(g_menu_path[i], "w");
        if (!f || fputs(g_menu_text[i], f) < 0) {
            O2N_ERR("menu: %s was not written; the choices last until the game closes", g_menu_path[i]);
        }
        if (f) {
            fclose(f);
        }
    }
    __atomic_store_n(&g_menu_save, false, __ATOMIC_RELEASE);
}
