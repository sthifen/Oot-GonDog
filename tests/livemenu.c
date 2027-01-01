#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "o2n/livemenu.h"
#include "o2n/menuart.h"
static O2nGameInfo gi;
static O2nConfig cfg, cfg2;
int main(int argc, char **argv)
{
    assert(argc > 1);
    o2n_config_defaults(&cfg);
    assert(o2n_game_info_load(&gi, argv[1]));
    printf("bad: option %u menu %u skip %u\n", gi.option_bad_line, gi.menu_bad_line, gi.skip_bad_line);
    assert(!gi.menu_bad_line && !gi.option_bad_line && !gi.skip_bad_line && gi.quality_n >= 2);
    static uint32_t page[1024];
    uint8_t rows[O2N_MENU_ROWS];
    const uint32_t n = o2n_menu_rows(&gi, rows, NULL);
    const int d = o2n_menu_quality(&gi, &cfg);
    assert(n && d >= 0); /* the defaults are one of the qualities */
    printf("default: %s\n", gi.quality[d].name);
    /* Every quality sets every word, so switching never leaves an old value. */
    for (uint32_t q = 0; q < gi.quality_n; q++) {
        assert(gi.quality[q].n && gi.quality[q].n <= n);
        memset(page, 0xff, sizeof(page));
        assert(o2n_menu_set_quality(&gi, &cfg, q) && o2n_menu_quality(&gi, &cfg) == (int)q);
        o2n_menu_words(&gi, &cfg, page);
        printf("%s:", gi.quality[q].name);
        for (uint32_t i = 0; i < gi.live_n; i++) {
            assert(page[gi.live[i].off / 4] != 0xffffffffu);
            assert(page[O2N_LIVE_SCALE / 4] != O2N_LIVE_AUTO);
        }
        for (uint32_t o = 0x804; o < 0x1000; o += 4) {
            if (page[o / 4] != 0xffffffffu) printf(" %03x=%08x", o, page[o / 4]);
        }
        puts("");
        char t[512];
        o2n_menu_save_text(&gi, &cfg, t, sizeof(t));
        o2n_config_defaults(&cfg2);
        assert(o2n_menu_load_text(&gi, &cfg2, t) && o2n_menu_quality(&gi, &cfg2) == (int)q);
    }
    o2n_config_defaults(&cfg2);
    assert(!o2n_menu_load_text(&gi, &cfg2, "nada\nres:zzz\n\nfps:game\n"));
    /* Buttons. */
    O2nMenu m = {0};
    const uint64_t both = O2N_MENU_PLUS | O2N_MENU_MINUS, R = 1ull << 14, L = 1ull << 12, D = 1ull << 15;
    uint64_t t = 1000;
    assert(o2n_menu_set_quality(&gi, &cfg, 0));
    assert(o2n_menu_step(&m, &gi, &cfg, O2N_MENU_PLUS, t) == 0 && !m.open);
    assert(o2n_menu_step(&m, &gi, &cfg, both, t += 30) == O2N_MENU_REDRAW && m.open);
    assert(o2n_menu_step(&m, &gi, &cfg, both, t += 30) == 0 && m.open); /* held */
    assert(o2n_menu_step(&m, &gi, &cfg, O2N_MENU_PLUS, t += 30) == 0);
    assert(o2n_menu_step(&m, &gi, &cfg, both, t += 30) == 0 && m.open); /* bounce */
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    assert(o2n_menu_step(&m, &gi, &cfg, L, t += 30) == 0); /* the first: no further */
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    assert(o2n_menu_step(&m, &gi, &cfg, R, t += 30) == O2N_MENU_CHANGED && o2n_menu_quality(&gi, &cfg) == 1);
    assert(o2n_menu_step(&m, &gi, &cfg, R, t += 100) == 0);
    assert(o2n_menu_step(&m, &gi, &cfg, R, t += 400) == O2N_MENU_CHANGED && o2n_menu_quality(&gi, &cfg) == 2);
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    /* Down the list: a row of the mods or the one that shows the rest keeps the quality, a fine one leaves it. */
    for (uint32_t i = 1; i < 40 && o2n_menu_quality(&gi, &cfg) >= 0; i++) {
        assert(o2n_menu_step(&m, &gi, &cfg, D, t += 30) == O2N_MENU_REDRAW && m.sel == i);
        o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
        if (o2n_menu_step(&m, &gi, &cfg, R, t += 30) == 0) { /* already its last value */
            o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
            o2n_menu_step(&m, &gi, &cfg, L, t += 30);
        }
        o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    }
    assert(o2n_menu_quality(&gi, &cfg) == -1);
    static O2nMenuView v;
    o2n_menu_view(&m, &gi, &cfg, 161, 598, NULL, &v);
    extern bool gd_spanish;
    assert(strstr(v.fps, "16 base / 60 FPS"));
    assert(!strcmp(v.item[0].name, "Preset"));
    bool generation = false, cap = false, draw_distance = false;
    for (uint32_t i = 0; i < v.n; ++i) {
        if (!strcmp(v.item[i].name, "Frame generation")) generation = true;
        if (!strcmp(v.item[i].name, "Frame rate limit")) cap = strstr(v.item[i].value, " FPS") != NULL;
        if (!strcmp(v.item[i].name, "Object draw distance")) draw_distance = true;
    }
    for (uint32_t i = 0; i < v.n; i++) printf("EN %s: %s\n", v.item[i].name, v.item[i].value); /* none in Spanish */
    assert(generation && cap && draw_distance);
    gd_spanish = true;
    o2n_menu_view(&m, &gi, &cfg, 161, 598, NULL, &v);
    assert(strstr(v.fps, "16 reales / 60 FPS"));
    assert(!strcmp(v.item[0].name, "Calidad"));
    gd_spanish = false;
    o2n_menu_view(&m, &gi, &cfg, 161, 598, NULL, &v);
    m.dock = true;
    o2n_menu_view(&m, &gi, &cfg, 273, 0, NULL, &v);
    assert(v.n > 10 && v.n <= n + 1 + gi.menu_part_n && !v.item[v.sel].head && v.dock);
    for (uint32_t i = 0; i < v.n; i++) {
        printf("%c%s%-18s %s\n", i == v.sel ? '*' : ' ', v.item[i].head ? "== " : "   ", v.item[i].name, v.item[i].value);
        assert(!strchr(v.item[i].value, '?'));
    }
    if (argc > 3) { /* the picture, for the eye */
        static uint8_t art[1 << 20];
        static uint32_t px[O2N_MENU_ART * O2N_MENU_ART];
        FILE *a = fopen(argv[2], "rb");
        const size_t an = a ? fread(art, 1, sizeof(art), a) : 0;
        assert(o2n_menu_draw(px, art, an, &v) && !o2n_menu_draw(px, "no", 2, &v));
        for (uint32_t i = 0; i < O2N_MENU_ART * O2N_MENU_ART; i++) {
            const uint32_t c = px[i], al = c >> 24;
            assert((c & 255) <= al && (c >> 8 & 255) <= al && (c >> 16 & 255) <= al);
        }
        FILE *o = fopen(argv[3], "wb");
        assert(o && fwrite(px, 1, sizeof(px), o) == sizeof(px) && !fclose(o));
    }
    assert(o2n_menu_step(&m, &gi, &cfg, O2N_MENU_B, t += 30) == O2N_MENU_REDRAW && !m.open && m.closing);
    o2n_menu_step(&m, &gi, &cfg, O2N_MENU_B, t += 30);
    assert(m.closing); /* still down: the game does not get it */
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    assert(!m.closing && !m.open);
    /* The automatic size: a scene of a given cost at the smallest size, half of it by pixels. */
    const uint32_t px[7] = {129, 168, 230, 279, 332, 452, 590}, bits[7] = {0x3f080000, 0x3f0888cf, 0x3f200000, 0x3f300000, 0x3f400000, 0x3f600000, 0x3f800000};
    for (uint32_t base = 15000; base <= 45000; base += 1000) {
        O2nAutoRes a = {.step = 1};
        uint32_t at = a.step, moves = 0, slow = 0, lag[8] = {0};
        for (uint32_t f = 0; f < 7200; f++) {
            const uint32_t us = base / 2 + base * px[at] / px[0] / 2;
            slow += us > 33300 && base < 26000;
            const uint32_t got = o2n_auto_res(&a, lag[f % 8] ? lag[f % 8] : us);
            lag[f % 8] = us;
            assert(got == bits[a.step]);
            moves += a.step != at;
            at = a.step;
        }
        printf("auto: %u us at the smallest size: step %u, %u moves, %u slow frames\n", base, at, moves, slow);
        assert(moves <= 4 && !slow && (base < 28500 || !at));
    }
    /* The one that only rises: never under step 1, and no slow frame of its own. */
    for (uint32_t base = 12000; base <= 45000; base += 1000) {
        O2nAutoRes a = {.step = 1, .low = 1};
        uint32_t at = 1, moves = 0, slow = 0, lag[8] = {0};
        for (uint32_t f = 0; f < 7200; f++) {
            const uint32_t us = base / 2 + base * px[at] / px[1] / 2;
            slow += us > 33300 && at > 1;
            o2n_auto_res(&a, lag[f % 8] ? lag[f % 8] : us);
            lag[f % 8] = us;
            assert(a.step >= 1);
            moves += a.step != at;
            at = a.step;
        }
        printf("rise: %u us at 547x308: step %u, %u moves, %u slow frames\n", base, at, moves, slow);
        assert(moves <= 5 && !slow && (base < 26500 || at == 1));
    }
    { /* a pause menu, then the scene again: down to the lowest in a few frames. */
        O2nAutoRes a = {.step = 1, .low = 1};
        uint32_t f = 0, down = 0;
        while (f++ < 2000) o2n_auto_res(&a, 9000);
        assert(a.step == 6);
        while (a.step > 1) { o2n_auto_res(&a, 45000); down++; }
        assert(a.step == 1 && down <= 3);
        for (f = 0; f < 5000; f++) o2n_auto_res(&a, 40000);
        assert(a.step == 1);
    }
    /* 20 a second: scenes of 40 to 80 ms at the whole size, 30 to 70 % of it by pixels. */
    for (uint32_t part = 20; part <= 65; part += 15) {
        static const uint32_t hp[8] = {590, 518, 452, 389, 332, 279, 230, 166};
        for (uint32_t base = 36000; base <= 80000; base += 4000) {
            O2nHoldRes h = {0};
            uint32_t at = 0, moves = 0, slow = 0, lag[8] = {0}, low = 0;
            for (uint32_t f = 0; f < 6000; f++) {
                const uint32_t us = base * (100 - part) / 100 + (uint32_t)((uint64_t)base * part * hp[at] / hp[0] / 100);
                slow += us > 47000; low = us;
                o2n_hold_res(&h, lag[f % 8] ? lag[f % 8] : us);
                lag[f % 8] = us;
                moves += h.down != at; at = h.down;
            }
            printf("hold: %u ms, %u%% by pixels: %u down, %u us, %u moves, %u slow frames of 6000\n", base / 1000, part, at, low, moves, slow);
            assert(moves <= 14 && (slow < 400 || at == 7));
        }
    }
    { /* the television's: never under 640x360 */
        O2nAutoRes a = {.step = 2, .low = 2};
        for (uint32_t f = 0; f < 5000; f++) { o2n_auto_res(&a, f % 900 < 300 ? 12000 : 45000); assert(a.step >= 2); }
    }
    { /* half the pixels: whole in a pause, half in a heavy scene, few changes */
        O2nWholeFit w = {0};
        uint32_t f = 0, n = 0;
        while (!o2n_whole_fits(&w, 15000)) { f++; assert(f < 100); }
        for (f = 0; f < 3000; f++) assert(o2n_whole_fits(&w, 20000));
        assert(o2n_whole_fits(&w, 400000) && o2n_whole_fits(&w, 20000)); /* one hitch */
        for (f = 0; o2n_whole_fits(&w, 40000); f++) assert(f < 5);
        for (f = 0; f < 9000; f++) assert(!o2n_whole_fits(&w, 34000));
        bool was = w.whole; /* at the limit: 17 ms half, 31 whole */
        for (f = 0; f < 18000; f++) { bool b = o2n_whole_fits(&w, w.whole ? 31000 : 17000); n += b != was; was = b; }
        printf("whole: %u changes in 10 minutes at the limit\n", n);
        assert(n < 40);
    }
    { /* the dock's own choices leave the mod rows alone */
        O2nConfig c = cfg;
        char live[512], mods[256], all[768];
        assert(o2n_menu_load_text(&gi, &c, "mod:malon\nres:768\n"));
        o2n_menu_load_live(&gi, &c, "res:tele\nnit:media\nmod:link\n");
        o2n_menu_save_live(&gi, &c, live, sizeof(live));
        o2n_menu_save_mods(&gi, &c, mods, sizeof(mods));
        o2n_menu_save_text(&gi, &c, all, sizeof(all));
        assert(strstr(live, "res:tele") && !strstr(live, "mod:") && strstr(mods, "mod:malon") && !strstr(mods, "res:"));
        assert(strlen(live) + strlen(mods) == strlen(all) && o2n_menu_rise(&gi, &c) == 2 && o2n_menu_auto(&gi, &c));
    }
    { /* light, then heavy, then light: down at once, up again later. */
        O2nAutoRes a = {0};
        uint32_t f = 0, down = 0;
        while (f++ < 2000) o2n_auto_res(&a, 15000);
        assert(a.step == 4);
        while (a.step) { o2n_auto_res(&a, 40000); down++; }
        assert(down < 90);
        for (f = 0; f < 4000; f++) o2n_auto_res(&a, 15000);
        assert(a.step == 4);
        o2n_auto_res(&a, 400000); /* one hitch */
        assert(a.step == 4);
    }
    { /* The made pictures: a row every quality turns off and the person turns on. */
        uint32_t flu = 0, page[1024] = {0}, at = 0;
        while (flu < gi.option_count && strcmp(gi.option[flu].name, "flu:on")) flu++;
        assert(flu < gi.option_count);
        uint8_t rows[O2N_MENU_ROWS];
        uint32_t live = 0;
        const uint32_t all = o2n_menu_rows(&gi, rows, &live);
        while (at < all && strncmp(gi.option[rows[at]].name, "flu:", 4)) at++;
        assert(at < live && all == live + 3);
        o2n_menu_words(&gi, &cfg, page);
        assert(page[O2N_LIVE_SMOOTH_CAP / 4] == 2 && page[O2N_LIVE_SHARP / 4] == 1);
        assert(o2n_menu_load_text(&gi, &cfg, "tope:60\n"));
        o2n_menu_words(&gi, &cfg, page);
        assert(page[O2N_LIVE_SMOOTH_CAP / 4] == 1);
        o2n_menu_words(&gi, &cfg, page);
        assert(!page[O2N_LIVE_SMOOTH / 4]);
        assert(o2n_menu_choose(&gi, &cfg, flu));
        for (uint32_t q = 0; q < gi.quality_n; q++) {
            assert(o2n_menu_set_quality(&gi, &cfg, q) && o2n_menu_quality(&gi, &cfg) == (int)q);
            o2n_menu_words(&gi, &cfg, page);
            assert(!page[O2N_LIVE_SMOOTH / 4]); /* every quality names it: off */
        }
        assert(o2n_menu_choose(&gi, &cfg, flu));
        char t2[1024];
        o2n_menu_save_text(&gi, &cfg, t2, sizeof(t2));
        assert(o2n_menu_load_text(&gi, &cfg, "lej:todas\n"));
        o2n_menu_words(&gi, &cfg, page);
        assert(!page[O2N_LIVE_LEAN / 4]);
        assert(o2n_menu_load_text(&gi, &cfg, "lej:simples\n"));
        o2n_menu_words(&gi, &cfg, page);
        assert(page[O2N_LIVE_LEAN / 4] == 0x3f800000u);
        {
            static const char *const k[] = {"flu:baja\n", "flu:on\n", "flu:calidad\n", "flu:alta\n", "flu:extrema\n"};
            for (uint32_t i = 0; i < 5; i++) {
                assert(o2n_menu_load_text(&gi, &cfg, k[i]));
                o2n_menu_words(&gi, &cfg, page);
                assert(page[O2N_LIVE_SMOOTH / 4] == i + 1);
            }
        }
        assert(strstr(t2, "flu:on") && o2n_menu_load_text(&gi, &cfg, "flu:off\n"));
        o2n_menu_words(&gi, &cfg, page);
        assert(!page[O2N_LIVE_SMOOTH / 4]);
        /* A file from before the row: off. */
    }
    puts("livemenu passed");
    return 0;
}
