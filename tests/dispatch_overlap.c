/* Which dispatches gpu_dispatch_overlap lets start beside the ones before
 * (o2n/overlap.h, tests/test_dispatch_overlap.py). */

#include "o2n/overlap.h"

#include <stdio.h>

static int g_bad;
#define CHECK(c)                                              \
    do {                                                      \
        if (!(c)) {                                           \
            printf("line %d: %s\n", __LINE__, #c);            \
            g_bad++;                                          \
        }                                                     \
    } while (0)

int main(void)
{
    const O2nOverlap o = {{5, 6}, 2, 13, 100};
    CHECK(o2n_overlap_lists(&o, 5) && o2n_overlap_lists(&o, 6) && !o2n_overlap_lists(&o, 0));
    O2nOverlapRun r = {0};
    CHECK(!o2n_overlap_join(&r, 1000, 1100, false)); /* the first one waits */
    CHECK(o2n_overlap_join(&r, 1100, 1200, false));  /* side by side */
    CHECK(o2n_overlap_join(&r, 900, 1000, false));
    CHECK(o2n_overlap_hits(&r, 1199, 1300) && !o2n_overlap_hits(&r, 1200, 1300));
    CHECK(!o2n_overlap_join(&r, 1150, 1250, false)); /* overlaps: waits, a new run */
    CHECK(r.n == 1);
    CHECK(o2n_overlap_join(&r, 1000, 1100, false));  /* the old run's memory is free again */
    CHECK(!o2n_overlap_join(&r, 5000, 5100, true));  /* reads what the run wrote */
    CHECK(!o2n_overlap_join(&r, 5000, 5100, false)); /* the same buffer twice */
    r.n = 0;                                         /* a barrier */
    CHECK(!o2n_overlap_join(&r, 7000, 7100, false));
    /* A full run waits and starts again. */
    r.n = 0;
    for (uint32_t i = 0; i < 3 * O2N_OVERLAP_RUN; i++) {
        CHECK(o2n_overlap_join(&r, i * 10, i * 10 + 10, false) == (i % O2N_OVERLAP_RUN != 0));
        CHECK(r.n <= O2N_OVERLAP_RUN);
    }
    if (!g_bad) {
        puts("dispatch overlap passed");
    }
    return g_bad != 0;
}
