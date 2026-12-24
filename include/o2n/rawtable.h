/* The pool table of raw global memory (nvn_dk.c raw_build): what goes in when
 * there are more blocks than the shaders' table has rows. Plain C, for the
 * host test too (tests/rawtable.c). */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t lo, hi, gpu; /* the game's addresses lo..hi are at gpu */
    uint32_t win;
} O2nRawEnt;

/* e: n entries sorted by lo. Entries that follow each other without a gap and
   go to the same place become one: nothing is lost. If more than max are left,
   the ones that send the pools' CPU addresses go (the game's shaders get GPU
   addresses, as in gmem_table, EVT123), then the last ones. *cpu, *lost: how
   many of each went. Returns the entries left. */
static inline uint32_t o2n_raw_fit(O2nRawEnt *e, uint32_t n, uint32_t max, uint32_t *cpu,
                                   uint32_t *lost)
{
    uint32_t m = 0;
    *cpu = *lost = 0;
    for (uint32_t k = 0; k < n; k++) {
        O2nRawEnt *p = m ? &e[m - 1] : 0;
        if (p && p->hi == e[k].lo && p->win == e[k].win && p->gpu - p->lo == e[k].gpu - e[k].lo) {
            p->hi = e[k].hi;
        } else {
            e[m++] = e[k];
        }
    }
    if (m <= max) {
        return m;
    }
    uint32_t j = 0;
    for (uint32_t k = 0; k < m; k++) {
        if (e[k].lo == e[k].gpu) {
            e[j++] = e[k];
        }
    }
    *cpu = m - j;
    if (j > max) {
        *lost = j - max;
        j = max;
    }
    return j;
}
