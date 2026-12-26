#pragma once

/*
 * The in-game menu (plus and minus together): a quality row over the option
 * groups that game.ini's quality lines name, all of them live.
 *
 *   live = @<option> 0x<offset> 0x<value>
 *       while the option is on, that word of the cave's data page
 *       (o2n/patch.h) holds the value; cave code reads it each time.
 *   quality = <name> <option> ...
 *       one step of the menu's first row: the choices it makes. The groups
 *       of these options are the menu's other rows, in the first line's order.
 *
 * Words of the page: 0x000 to 0x7ff are the frozen view's (92-offcam-edges),
 * 0x800 is the menu's own (1: the game gets no buttons), 0x804 on are for the
 * profile, and from 0xf00 on the runtime reads them itself.
 *
 * Pure: no switch.h, so the tests build it (tests/test_livemenu.py).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "o2n/config.h"

#define O2N_LIVE_OPEN 0x800u /* the page's word that keeps the buttons from the game */
#define O2N_LIVE_FIRST 0x804u
#define O2N_LIVE_HIDE 0xf00u /* gpu_hide_pieces' limit, 0 off */

/* HidNpadButton_*, the ones the menu takes. */
#define O2N_MENU_A (1ull << 0)
#define O2N_MENU_B (1ull << 1)
#define O2N_MENU_PLUS (1ull << 10)
#define O2N_MENU_MINUS (1ull << 11)
#define O2N_MENU_LEFT ((1ull << 12) | (1ull << 16))
#define O2N_MENU_UP ((1ull << 13) | (1ull << 17))
#define O2N_MENU_RIGHT ((1ull << 14) | (1ull << 18))
#define O2N_MENU_DOWN ((1ull << 15) | (1ull << 19))
#define O2N_MENU_REPEAT_MS 220u

#define O2N_MENU_COLS 38u
#define O2N_MENU_LINES (O2N_MENU_ROWS + 5u)

typedef struct {
    bool open, closing; /* closing: shut, the game waits for the buttons' release */
    bool combo;         /* plus and minus are still down */
    uint32_t sel;       /* 0 the quality row, then the groups */
    uint64_t last;      /* the buttons of the step before */
    uint64_t moved_ms;
} O2nMenu;

enum { O2N_MENU_NOTHING, O2N_MENU_REDRAW, O2N_MENU_CHANGED };

/* The first option of each row's group; returns how many (0: no menu). */
uint32_t o2n_menu_rows(const O2nGameInfo *gi, uint8_t rows[O2N_MENU_ROWS]);
/* The quality whose every choice cfg makes, or -1 (the player's own mix). */
int o2n_menu_quality(const O2nGameInfo *gi, const O2nConfig *cfg);
bool o2n_menu_choose(const O2nGameInfo *gi, O2nConfig *cfg, uint32_t option);
bool o2n_menu_set_quality(const O2nGameInfo *gi, O2nConfig *cfg, uint32_t q);
/* One step with the buttons held now; O2N_MENU_CHANGED: cfg changed. */
int o2n_menu_step(O2nMenu *m, const O2nGameInfo *gi, O2nConfig *cfg, uint64_t buttons,
                  uint64_t now_ms);
/* The words the page is to hold: page is O2N_CAVE_DATA_BYTES long. Offsets no
   live line that is on names keep what they had. */
void o2n_menu_words(const O2nGameInfo *gi, const O2nConfig *cfg, volatile uint32_t *page);
/* The menu's lines, in the console font's code page 437. *sel: the line to
   mark. Returns how many. */
uint32_t o2n_menu_text(const O2nMenu *m, const O2nGameInfo *gi, const O2nConfig *cfg,
                       uint32_t fps10, char out[O2N_MENU_LINES][O2N_MENU_COLS + 1], uint32_t *sel);
/* The menu's file: "<option>" a line. Unknown names and other rows' options
   are passed over. */
size_t o2n_menu_save_text(const O2nGameInfo *gi, const O2nConfig *cfg, char *out, size_t outsz);
bool o2n_menu_load_text(const O2nGameInfo *gi, O2nConfig *cfg, const char *text);
