/* Which dispatches gpu_dispatch_every leaves out (o2n/every.h,
 * tests/test_dispatch_every.py). */

#include "o2n/every.h"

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
    O2nEvery e[2] = {{.key = {1, 2, 3}, .n = 3, .every = 3}, {.key = {9}, .n = 1, .every = 2}};
    /* Whole rounds, one of three. */
    for (uint64_t p = 100; p < 130; p++) {
        const bool out = (p - 100) % 3 != 0;
        CHECK(o2n_every_skip(e, 2, 1, p) == out);
        for (int i = 0; i < 16; i++) {
            CHECK(o2n_every_skip(e, 2, 2, p) == out);
        }
        CHECK(o2n_every_skip(e, 2, 3, p) == out);
        CHECK(o2n_every_skip(e, 2, 9, p) == ((p & 1) != 0));
        CHECK(!o2n_every_skip(e, 2, 7, p));
    }
    CHECK(e[0].rounds == 30 && e[0].left == 20);
    /* A present in the middle of a round does not split it. */
    CHECK(!o2n_every_skip(e, 2, 1, 130));
    CHECK(!o2n_every_skip(e, 2, 2, 131));
    CHECK(!o2n_every_skip(e, 2, 3, 131));
    CHECK(o2n_every_skip(e, 2, 1, 131));
    CHECK(o2n_every_skip(e, 2, 3, 132));
    /* After a pause it runs. */
    CHECK(!o2n_every_skip(e, 2, 1, 136));
    /* Nothing is left out before a round was seen. */
    O2nEvery f = {.key = {1, 2}, .n = 2, .every = 3};
    CHECK(!o2n_every_skip(&f, 1, 2, 5));
    CHECK(!o2n_every_skip(&f, 1, 1, 5));
    if (!g_bad) {
        puts("dispatch every passed");
    }
    return g_bad != 0;
}
