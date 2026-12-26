#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "o2n/livemenu.h"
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
    const uint32_t n = o2n_menu_rows(&gi, rows);
    assert(n && o2n_menu_quality(&gi, &cfg) == 0); /* the defaults are the first quality */
    /* Every quality sets every word, so switching never leaves an old value. */
    for (uint32_t q = 0; q < gi.quality_n; q++) {
        assert(gi.quality[q].n == n);
        memset(page, 0xff, sizeof(page));
        assert(o2n_menu_set_quality(&gi, &cfg, q) && o2n_menu_quality(&gi, &cfg) == (int)q);
        o2n_menu_words(&gi, &cfg, page);
        printf("%s:", gi.quality[q].name);
        for (uint32_t i = 0; i < gi.live_n; i++) {
            assert(page[gi.live[i].off / 4] != 0xffffffffu);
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
    assert(o2n_menu_step(&m, &gi, &cfg, D, t += 30) == O2N_MENU_REDRAW && m.sel == 1);
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    assert(o2n_menu_step(&m, &gi, &cfg, L, t += 30) == O2N_MENU_CHANGED && o2n_menu_quality(&gi, &cfg) == -1);
    char out[O2N_MENU_LINES][O2N_MENU_COLS + 1];
    uint32_t sel, l = o2n_menu_text(&m, &gi, &cfg, 273, out, &sel);
    assert(l == n + 5 && l <= O2N_MENU_LINES);
    for (uint32_t i = 0; i < l; i++) {
        assert(strlen(out[i]) == O2N_MENU_COLS);
        printf("%c|%s|\n", i == sel ? '*' : ' ', out[i]);
    }
    assert(o2n_menu_step(&m, &gi, &cfg, O2N_MENU_B, t += 30) == O2N_MENU_REDRAW && !m.open && m.closing);
    o2n_menu_step(&m, &gi, &cfg, O2N_MENU_B, t += 30);
    assert(m.closing); /* still down: the game does not get it */
    o2n_menu_step(&m, &gi, &cfg, 0, t += 30);
    assert(!m.closing && !m.open);
    puts("livemenu passed");
    return 0;
}
