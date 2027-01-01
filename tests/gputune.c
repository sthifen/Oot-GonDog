/* o2n/gputune.h: it finds the better way in noise and a drifting scene, leaves what makes no difference. */
#include "o2n/gputune.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* gain: us a technique takes off; the time of a frame is known lag frames later. */
static uint32_t play(uint32_t want, const int *gain, uint32_t n, uint32_t frames, uint32_t lag, int drift, bool loads)
{
    O2nGpuTune t = {.n = n, .want = want};
    uint32_t past[16] = {0}, now = want;
    for (uint32_t f = 0; f < frames; f++) {
        past[f % 16] = now;
        const uint32_t m = f >= lag ? past[(f - lag) % 16] : want;
        int us = 50000 + (int)(f * drift) / 10 + rand() % 4000 - 2000;
        for (uint32_t k = 0; k < n; k++) {
            us -= m >> k & 1 ? gain[k] : 0;
        }
        if (loads && f % 97 < 9) {
            us = 300000;
        }
        now = o2n_gpu_tune(&t, (uint32_t)us);
    }
    return t.want;
}

int main(void)
{
    srand(7);
    const uint32_t one = 4 * O2N_GPU_TUNE_TURN * O2N_GPU_TUNE_BLOCKS;
    for (uint32_t i = 0; i < 200; i++) {
        const int g[2] = {2500, -2500}, z[2] = {0, 0};
        CHECK(play(2, g, 2, 2 * one + 5, 1 + i % 7, (int)(i % 41) - 20, i % 3 == 0) == 1);
        CHECK(play(1, g, 2, 2 * one + 5, 1 + i % 7, 0, false) == 1);
        CHECK(play(2, z, 2, one / 2, 3, 0, false) == 2); /* no verdict yet: as it was */
    }
    /* prueba167: 0.4 ms of 50, found in most places */
    uint32_t found = 0;
    for (uint32_t i = 0; i < 200; i++) {
        const int s[1] = {400};
        found += play(0, s, 1, one + 5, 3, 0, false) == 1;
    }
    printf("0.4 ms found %u of 200\n", found);
    CHECK(found >= 120);
    uint32_t moved = 0;
    for (uint32_t i = 0; i < 200; i++) {
        const int z[2] = {0, 0};
        moved += play(2, z, 2, 2 * one + 5, 3, 0, false) != 2;
    }
    printf("no gain, moved %u of 200\n", moved);
    CHECK(moved <= 40); /* one that gains nothing costs nothing either */
    O2nGpuTune t = {.n = 1, .want = 1};
    for (uint32_t i = 0; i < 4000; i++) {
        o2n_gpu_tune(&t, 12000); /* light frames say nothing */
    }
    CHECK(t.want == 1 && !t.done);
    /* prueba160: on, every frame takes 200 ms; off, 60 */
    for (uint32_t lag = 1; lag < 8; lag++) {
        O2nGpuTune s = {.n = 1, .want = 1};
        uint32_t past[16], now = 1;
        for (uint32_t i = 0; i < 16; i++) {
            past[i] = 1;
        }
        for (uint32_t f = 0; f < one + 5; f++) {
            past[f % 16] = now;
            now = o2n_gpu_tune(&s, past[(f + 16 - lag) % 16] & 1 ? 200000 : 60000);
        }
        CHECK(s.want == 0 && s.done == 1);
    }
    puts("ok");
    return 0;
}
