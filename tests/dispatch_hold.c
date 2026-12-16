/* Rounds of compute that gpu_dispatch_hold holds (o2n/hold.h,
 * tests/test_dispatch_hold.py). */

#include "o2n/hold.h"

#include <stdio.h>

static int g_bad;
#define CHECK(c)                                              \
    do {                                                      \
        if (!(c)) {                                           \
            printf("line %d: %s\n", __LINE__, #c);            \
            g_bad++;                                          \
        }                                                     \
    } while (0)

static uint32_t g_count; /* the list's counter, as the GPU has it */

/* One frame: the counter set back (or not: reset), two shaders. */
static bool frame(O2nHold *h, uint64_t p, uint64_t at, bool reset)
{
    if (reset && !o2n_hold_update(h, at, 16, p)) {
        g_count = 0;
    }
    const bool out = o2n_hold_dispatch(h, 0, p);
    CHECK(o2n_hold_dispatch(h, 1, p) == out);
    if (!out) {
        o2n_hold_buffer(h, at, 0x1000, false);
        o2n_hold_buffer(h, at, 12, true);
        o2n_hold_buffer(h, 0x900000 + (p % 3) * 0x1000, 0x400, false); /* the game's, in turns */
        g_count += 5;
    }
    return out;
}

int main(void)
{
    O2nHold h = {.key = {1, 2}, .n = 2, .every = 3};
    CHECK(o2n_hold_key(&h, 2) == 1 && o2n_hold_key(&h, 3) == -1);
    /* Proven first, then one of three; the list is never empty or doubled. */
    uint32_t left = 0;
    for (uint64_t p = 100; p < 160; p++) {
        const bool out = frame(&h, p, 0x10000, true);
        CHECK(p >= 100 + O2N_HOLD_PROVE || !out);
        CHECK(g_count == 5);
        left += out;
    }
    CHECK(left >= 34 && left <= 38);
    /* Larger updates and others' buffers pass. */
    CHECK(!o2n_hold_update(&h, 0x10000, 65, 160));
    CHECK(!o2n_hold_update(&h, 0x20000, 16, 160));
    /* Other buffers: at once every round runs, until proven again. */
    for (uint64_t p = 160; p < 163; p++) {
        frame(&h, p, 0x30000, true);
    }
    uint32_t ran = 0;
    for (uint64_t p = 163; p < 166; p++) {
        ran += !frame(&h, p, 0x30000, true);
        CHECK(g_count == 5);
    }
    CHECK(ran >= 2);
    /* After a pause it runs. */
    for (uint64_t p = 166; p < 190; p++) {
        frame(&h, p, 0x30000, true);
    }
    CHECK(!frame(&h, 200, 0x30000, true) && g_count == 5);
    /* A present between the updates and the shaders: the list stays whole. */
    O2nHold s = {.key = {1, 2}, .n = 2, .every = 3};
    uint32_t count = 0;
    left = 0;
    for (uint64_t p = 1; p < 60; p++) {
        /* From the tenth round on, the present comes in the middle of it. */
        const uint64_t mid = p >= 10;
        if (!o2n_hold_update(&s, 0x10000, 64, p)) {
            count = 0;
        }
        if (!o2n_hold_dispatch(&s, 0, p + mid)) {
            o2n_hold_buffer(&s, 0x10000, 0x1000, false);
            o2n_hold_buffer(&s, 0x10010, 12, true); /* args in the update, not at its start */
            count += 5;
        } else {
            left++;
        }
        CHECK(count == 5);
    }
    CHECK(left > 3);
    /* Updates after the first shader: never held. */
    O2nHold l = {.key = {1, 2}, .n = 2, .every = 3};
    for (uint64_t p = 1; p < 60; p++) {
        CHECK(!o2n_hold_dispatch(&l, 0, p));
        o2n_hold_buffer(&l, 0x10000, 64, true);
        CHECK(!o2n_hold_update(&l, 0x10000, 16, p));
    }
    /* A place without the line's first shader. */
    O2nHold w = {.key = {1, 2, 3}, .n = 3, .every = 3};
    left = 0;
    for (uint64_t p = 1; p < 60; p++) {
        if (!o2n_hold_update(&w, 0x10000, 16, p)) {
            g_count = 0;
        }
        const bool out = o2n_hold_dispatch(&w, 1, p);
        CHECK(o2n_hold_dispatch(&w, 2, p) == out);
        if (!out) {
            o2n_hold_buffer(&w, 0x10000, 12, true);
            g_count += 5;
        }
        CHECK(g_count == 5);
        left += out;
    }
    CHECK(left > 30);
    /* Counters set back in a way not seen: never held. */
    O2nHold u = {.key = {1, 2}, .n = 2, .every = 3};
    for (uint64_t p = 1; p < 60; p++) {
        CHECK(!frame(&u, p, 0x10000, false));
    }
    /* Too many buffers: never held. */
    O2nHold m = {.key = {1}, .n = 1, .every = 3};
    for (uint64_t p = 1; p < 30; p++) {
        o2n_hold_update(&m, 0x1000, 16, p);
        CHECK(!o2n_hold_dispatch(&m, 0, p));
        for (uint64_t b = 1; b < O2N_HOLD_BUFS + 4u; b++) {
            o2n_hold_buffer(&m, b << 12, 64, b == 1);
        }
    }
    if (!g_bad) {
        puts("dispatch hold passed");
    }
    return g_bad != 0;
}
