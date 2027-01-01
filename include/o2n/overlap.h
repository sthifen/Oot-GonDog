/*
 * Compute dispatches that may run at the same time (nvn_dk.c,
 * gpu_dispatch_overlap).
 *
 * The runtime puts work of the 3D engine before each dispatch of the game's
 * compute queue (a time mark for the stall report, a cache invalidation), and
 * the GPU ends its compute work when the channel goes from one engine to the
 * other. So dispatches the game set no barrier between ran one by one: in
 * Zelda a hundred small steps of particles, each with a buffer of its own. The
 * shaders of the profile's line write one storage buffer, bytes long for each
 * workgroup; a run of them goes on without those waits while no two touch the
 * same memory. A buffer already written in the run ends it, and so does
 * anything that is not a bind (nvn_dk.c ov_keeps): the next dispatch waits.
 *
 * Portable: tested on the host (tests/dispatch_overlap.c).
 */
#ifndef O2N_OVERLAP_H
#define O2N_OVERLAP_H

#include <stdbool.h>
#include <stdint.h>

#define O2N_OVERLAP_KEYS 8u
#define O2N_OVERLAP_RUN 64u /* deko3d holds 128 compute jobs a queue */

typedef struct {
    uint64_t key[O2N_OVERLAP_KEYS];
    uint32_t n;
    uint32_t slot;  /* the storage buffer they write */
    uint32_t bytes; /* of it, for each workgroup */
} O2nOverlap;

typedef struct {
    uint64_t lo[O2N_OVERLAP_RUN], hi[O2N_OVERLAP_RUN]; /* written since the last wait */
    uint32_t n;
} O2nOverlapRun;

static inline bool o2n_overlap_lists(const O2nOverlap *o, uint64_t key)
{
    for (uint32_t i = 0; i < o->n; i++) {
        if (o->key[i] == key) {
            return true;
        }
    }
    return false;
}

/* Whether memory at lo, below hi, was written in the run. */
static inline bool o2n_overlap_hits(const O2nOverlapRun *r, uint64_t lo, uint64_t hi)
{
    for (uint32_t i = 0; i < r->n; i++) {
        if (lo < r->hi[i] && r->lo[i] < hi) {
            return true;
        }
    }
    return false;
}

/* A listed dispatch writes [lo, hi): true when it may start beside the run's.
   False: it waits, and a new run begins with it. blocked: it reads what the
   run wrote. */
static inline bool o2n_overlap_join(O2nOverlapRun *r, uint64_t lo, uint64_t hi, bool blocked)
{
    const bool with = r->n && r->n < O2N_OVERLAP_RUN && !blocked && !o2n_overlap_hits(r, lo, hi);
    if (!with) {
        r->n = 0;
    }
    r->lo[r->n] = lo;
    r->hi[r->n] = hi;
    r->n++;
    return with;
}

#endif
