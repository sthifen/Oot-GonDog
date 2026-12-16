/*
 * Compute dispatches made in one frame of n (nvn_dk.c, gpu_dispatch_every).
 *
 * Some effects are made anew every frame on the compute queue though a picture
 * a few frames old would do: in Zelda the waves of the water, 18 dispatches of
 * 256x256. A line of the profile names one round: n, and the shaders of the
 * round, the one that starts it first. Whether a round runs is decided at its
 * first shader, once a present, and holds for the line's other shaders until
 * the next round, so no round is made by halves when a present comes in the
 * middle of it. A round always runs after a pause, as at a change of scene.
 * An odd n is the safer one: if the game takes turns with two pictures, both
 * are still made in turn.
 *
 * Portable: tested on the host (tests/dispatch_every.c).
 */
#ifndef O2N_EVERY_H
#define O2N_EVERY_H

#include <stdbool.h>
#include <stdint.h>

#define O2N_EVERY_LINES 8u
#define O2N_EVERY_KEYS 8u

typedef struct {
    uint64_t key[O2N_EVERY_KEYS]; /* key[0] starts a round */
    uint32_t n, every;
    bool decided, skip;
    uint64_t seen; /* the present of the last round */
    uint64_t ran;  /* the present of the last round that ran */
    uint64_t rounds, left; /* since the last summary */
} O2nEvery;

/* Whether the dispatch of shader key is left out. */
static inline bool o2n_every_skip(O2nEvery *e, uint32_t lines, uint64_t key, uint64_t present)
{
    for (uint32_t i = 0; i < lines; i++, e++) {
        for (uint32_t k = 0; k < e->n; k++) {
            if (e->key[k] != key) {
                continue;
            }
            if (!k && (!e->decided || e->seen != present)) {
                e->skip = e->decided && present > e->seen && present - e->seen <= 2u &&
                          present - e->ran < e->every;
                e->decided = true;
                e->seen = present;
                if (!e->skip) {
                    e->ran = present;
                }
                e->rounds++;
                e->left += e->skip;
            }
            return e->decided && e->skip;
        }
    }
    return false;
}

#endif
