#ifndef O2N_SHENTRY_H
#define O2N_SHENTRY_H
#include <stdbool.h>
#include <stdint.h>
/* The shaders a run needs up to the end of its first scene's start (prueba176).
 *
 * Ocarina of Time loads 55 shaders in the title and then, as the world is
 * entered, about 1000 within some seconds: in 11 runs the same ones but for the
 * places visited. A run's part: its loads up to the first time O2N_EN_BURST came
 * within O2N_EN_WITHIN_MS, and what came within O2N_EN_FOR_MS of that burst's
 * first. Runs without such a burst give nothing.
 */
#define O2N_EN_BURST 700u
#define O2N_EN_WITHIN_MS 12000u
#define O2N_EN_FOR_MS 14000u

/* ms: the first loads' times of one run, in order. How many of them count. */
static inline uint32_t o2n_en_part(const uint32_t *ms, uint32_t stride, uint32_t n)
{
#define O2N_EN_MS(i) (*(const uint32_t *)(const void *)((const char *)ms + (uint64_t)(i) * stride))
    uint32_t i = 0;
    for (uint32_t j = 0; j < n; j++) {
        while (O2N_EN_MS(j) - O2N_EN_MS(i) > O2N_EN_WITHIN_MS) {
            i++;
        }
        if (j - i + 1u >= O2N_EN_BURST) {
            uint32_t k = j + 1u;
            while (k < n && O2N_EN_MS(k) - O2N_EN_MS(i) <= O2N_EN_FOR_MS) {
                k++;
            }
            return k;
        }
    }
    return 0;
#undef O2N_EN_MS
}
#endif
