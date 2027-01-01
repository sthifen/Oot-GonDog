/*
 * When the pack store's pages are written to the SD card, and from how much
 * free memory on their copies in memory go (memory_pack_card and
 * memory_pack_card_below in game.ini; src/runtime/reclaim.c card_tick).
 *
 * The game reads its own files from that card, and a card may answer a write
 * after seconds: EVT174 wrote 234 MiB while the Temple of Time stood, the
 * longest write took 3.6 s, and frames of 0.4 to 2.6 s waited for shaders and
 * packed memory behind them. With memory_pack_card_below nothing is written in
 * play while that much is free. A scene that loads, or a map that found no
 * memory, still goes by the old limits. Portable: tested on the host.
 */
#ifndef O2N_CARDWHEN_H
#define O2N_CARDWHEN_H

#include <stdbool.h>
#include <stdint.h>

#define O2N_CARD_DROP_BELOW (256ull << 20) /* copies in memory go below this much free */
#define O2N_CARD_DROP_TO (384ull << 20)    /* up to this much */
#define O2N_CARD_LOAD_BELOW (512ull << 20) /* a scene that loads: written ahead below this */
/* In play nothing is written ahead of need. Prueba167 and 168 did, from 192 MiB
   above the limit: 229 and 285 MiB went to the card in play in place of 99, and
   single reads behind them took 118, 172 and 195 ms, each a frame of 0.13 to
   0.2 s. What a scene that loads needs is written while it loads. */
#define O2N_CARD_PLAY_MORE (64ull << 20)   /* in play: up to so much above the limit */

/* The opening (prueba168): from the start until memory first runs short, that is
   the title and the menus. In prueba167 it lasted 20 s with some 500 MiB free,
   the card stood still and packing rested 500 ms between stages; then the save
   took all of it and frames of 0.4 to 2.5 s waited for 2 to 8 MiB at a time.
   So there packing hardly rests, and what is packed is written at once. */
#define O2N_OPENING_ENDS (256ull << 20)   /* this little free: it is over */
#define O2N_OPENING_BELOW (1280ull << 20) /* packed and written below this much free */
#define O2N_OPENING_REST_NS (100ull * 1000000ull) /* between two packing stages */

/* over: it ended before; oom: a map found no memory. Once over, over for good. */
static inline bool o2n_opening_over(bool over, bool oom, uint64_t left)
{
    return over || oom || left < O2N_OPENING_ENDS;
}

typedef enum {
    O2N_CARD_REST,  /* the card is left alone */
    O2N_CARD_AHEAD, /* a run is written ahead of need, then the card rests */
    O2N_CARD_SHORT  /* memory is short: copies go, more is written at once */
} O2nCardDo;

/* left: free memory; below: memory_pack_card_below in bytes (0: no such limit);
   oom: a map found no memory; fast: a scene loads, or next to nothing is free.
   *to: for O2N_CARD_SHORT, the free memory to get to. */
static inline O2nCardDo o2n_card_when(uint64_t left, uint64_t below, bool oom, bool fast,
                                      uint64_t *to);

/* The same with memory_pack_keep (bytes; 0: none): the limits of a scene that
   loads are that much and O2N_CARD_PLAY_MORE above it. What is written ahead
   stays in memory. */
static inline O2nCardDo o2n_card_when_keep(uint64_t left, uint64_t below, bool oom, bool fast,
                                           uint64_t keep, uint64_t *to)
{
    if (!keep || oom || !below || !fast) {
        return o2n_card_when(left, below, oom, fast, to);
    }
    *to = keep + O2N_CARD_PLAY_MORE;
    if (left < keep) {
        return O2N_CARD_SHORT;
    }
    return left < O2N_CARD_LOAD_BELOW ? O2N_CARD_AHEAD : O2N_CARD_REST;
}

static inline O2nCardDo o2n_card_when(uint64_t left, uint64_t below, bool oom, bool fast,
                                      uint64_t *to)
{
    *to = O2N_CARD_DROP_TO;
    if (oom) {
        return O2N_CARD_SHORT;
    }
    if (!below || fast) {
        if (left < O2N_CARD_DROP_BELOW) {
            return O2N_CARD_SHORT;
        }
        return !below || left < O2N_CARD_LOAD_BELOW ? O2N_CARD_AHEAD : O2N_CARD_REST;
    }
    *to = below + O2N_CARD_PLAY_MORE;
    return left < below ? O2N_CARD_SHORT : O2N_CARD_REST;
}

#endif
